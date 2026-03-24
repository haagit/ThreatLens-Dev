from django.shortcuts import render
from django.http import JsonResponse, Http404
from django.shortcuts import get_object_or_404
from policy.models import WhiteListPolicies, PacketDetectionLogs, BlackListPolicies
from django.contrib.admin.models import LogEntry, CHANGE
from django.contrib.contenttypes.models import ContentType

STATUS = WhiteListPolicies.Status


def policy_index(request):
    # 상단 카드에 들어갈 실시간 수치 계산 (나중에 DB 연동)
    # WhiteListPolicies
    active_whitelist_count = WhiteListPolicies.objects.filter(is_apply=WhiteListPolicies.Status.ACTIVE).count()
    total_whitelist_count = WhiteListPolicies.objects.exclude(is_apply=WhiteListPolicies.Status.DELETED).count()
    whitelist_percent = 0
    if total_whitelist_count > 0:
        whitelist_percent = int((active_whitelist_count / total_whitelist_count) * 100)
    
    # BlackListPolicies
    active_blacklist_count = BlackListPolicies.objects.filter(is_apply=BlackListPolicies.Status.ACTIVE).count()
    total_blacklist_count = BlackListPolicies.objects.exclude(is_apply=BlackListPolicies.Status.DELETED).count()
    blacklist_percent = 0
    if total_blacklist_count > 0:
        blacklist_percent = int((active_blacklist_count / total_blacklist_count) * 100)
    
    # AI 생성 수치 (created_source=2)
    ai_generated_count = BlackListPolicies.objects.filter(created_source=2).count()
    
    
    # 목록용 최근 데이터 조회
    recent_whitelist = WhiteListPolicies.objects.all().order_by('-created_at')[:10]
    recent_blacklist = BlackListPolicies.objects.all().order_by('-created_at')[:10]
    
    return render(request, 'policy/policy_main.html', {
        # 카드용
        'active_whitelist': active_whitelist_count,
        'total_whitelist': total_whitelist_count,
        'whitelist_percent': whitelist_percent,
        'active_blacklist': active_blacklist_count,
        'total_blacklist' : total_blacklist_count,
        'blacklist_percent' : blacklist_percent,
        'ai_generated': ai_generated_count,
        # 목록용
        'recent_whitelist': recent_whitelist,
        'recent_blacklist': recent_blacklist,
        'Status': WhiteListPolicies.Status,
    })
    
    
def policy_detail(request, policy_id):
    # 0. ID 접두사를 통해 모델 결정 (w_: 화이트리스트, b_: 블랙리스트)
    if policy_id.startswith('w'):
        model_class = WhiteListPolicies
    elif policy_id.startswith('b'):
        model_class = BlackListPolicies
    else:
        raise Http404("잘못된 정책 형식입니다.")
    
    # 1. 기본 정책 정보 조회
    policy = get_object_or_404(model_class, pk=policy_id)
    
    # 2. 변경 이력 조회 (DjangoAdminLog 활용)
    ct = ContentType.objects.get_for_model(model_class)
    history = LogEntry.objects.filter(
        content_type=ct,
        object_id=str(policy.pk),
    ).order_by('-action_time')[:5]
    
    history_data = []
    for h in history:
        # 액션 타입 결정
        if h.is_addition():
            action_type = "등록"
            label_class = "badge bg-green-lt text-white"
        elif h.is_change():
            action_type = "수정"
            label_class = "badge bg-orange-lt text-white"
        elif h.is_deletion():
            action_type = "삭제"
            label_class = "badge bg-red-lt text-white"
        else:
            action_type = "기타"
            label_class = "badge bg-secondary-lt text-white"
            
        # 1. 기존 변경 메시지 가져오기 (예: "블랙리스트 수정 (위험도: 2...)")
        original_msg = h.get_change_message()
        
        # 2. 정책의 현재 메모(description) 가져오기
        # 값이 있으면 대괄호 등으로 감싸서 가독성을 높여줍니다.
        memo = f" | 비고: {policy.description}" if policy.description else ""
        
        # 3. 두 메시지를 합침
        full_msg = f"{original_msg}{memo}"

        history_data.append({
            'user': h.user.username,
            'time': h.action_time.strftime('%Y-%m-%d %H:%M'),
            'msg':full_msg,                # 구체적인 변경 항목
            'action_type': action_type,    # 등록/수정/삭제 명칭
            'label_class': label_class     # CSS 클래스
        })

    # 3. 최근 탐지 로그 요약 (PacketDetectionLogs 활용)
    recent_logs = PacketDetectionLogs.objects.filter(policy_id=policy_id).order_by('-detected_at')[:5]
    detection_count = PacketDetectionLogs.objects.filter(policy_id=policy_id).count()
    
    log_data = [{
        'time': l.detected_at.strftime('%m-%d %H:%M'),
        'src_ip': l.src_ip,
        'dst_ip': l.dst_ip,
        'port_info': f"{l.src_port} → {l.dst_port}",
        'proto': "TCP" if l.protocol == 6 else "UDP" if l.protocol == 17 else l.protocol,
        'ai_score': float(l.ai_score) if l.ai_score else 0.0,
        'action': "허용" if l.action_taken == 1 else "차단" # 예시 기준
    } for l in recent_logs]

    return JsonResponse({
        'policy_id': policy.policy_id,
        'policy_name': policy.policy_name,
        'domain': policy.domain,
        'is_apply': policy.is_apply,
        'description': policy.description or "등록된 메모가 없습니다.",
        'creator': policy.creator.username,
        'created_at': policy.created_at.strftime('%Y-%m-%d %H:%M'),
        'detection_count': detection_count,
        'history': history_data,
        'recent_logs': log_data,
        # 블랙리스트일 때만 유효한 추가 필드들
        'category': getattr(policy, 'category', '-'),
        'danger_level': getattr(policy, 'danger_level', '-')
    })

