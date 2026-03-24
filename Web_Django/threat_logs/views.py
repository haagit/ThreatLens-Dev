from django.shortcuts import render
from django.core.paginator import Paginator
from django.contrib.auth.decorators import login_required
import logging
from django.db.models import Q
from django.utils.dateparse import parse_date
from datetime import datetime, time
from django.db import transaction
from django.contrib import messages
from django.shortcuts import redirect
from policy.models import PacketDetectionLogs, BlackListPolicies, AuthUser, WhiteListPolicies
from django.http import JsonResponse
from django.utils import timezone
from policy.views.utils import export_to_response, signal_policy_update

logger = logging.getLogger(__name__)

@login_required
def get_log_detail(request, log_id):
    """
    특정 로그의 상세 정보를 비동기(Ajax)로 제공하는 뷰
    테이블인덱스 키 활용 : log_id(PK), detected_at, matched_type, domain
    ! src_ip, dst_ip 에는 인덱스 설정X 특정 ip 로그 조회 기능 고려시 인덱스 추가 필요
    """
    try:
        # PK(log_id) 는 인덱스를 타기 때문에 매우 빠릅니다.
        log = PacketDetectionLogs.objects.get(log_id=log_id)
        
        data = {
            'log_id': log.log_id,
            'detected_at': log.detected_at.strftime('%Y-%m-%d %H:%M:%S'),
            'src_ip': log.src_ip,
            'dst_ip': log.dst_ip,
            'src_port': log.src_port,
            'dst_port': log.dst_port,
            'protocol': log.protocol,
            'domain': log.domain if log.domain else '-',
            'request_url': log.request_url if log.request_url else '-',
            'matched_type': log.matched_type,
            'action_taken': log.action_taken,
            'ai_score': str(log.ai_score) if log.ai_score else '0.00',
            'description': log.description,
            'ttl': log.ttl,
            'src_mac': log.src_mac,
            'dst_mac': log.dst_mac,
            'policy_id': log.policy_id,
            'ai_version': log.ai_version,
            'threshold': str(log.threshold) if log.threshold else '0.00',
            
        }
        #화이트리스트(1)인 경우 정책 테이블 조회
        if log.matched_type == 1 and log.policy_id:
            try:
                policy = WhiteListPolicies.objects.get(policy_id=log.policy_id)
                data['policy_detail'] = {
                    'policy_name': policy.policy_name,
                    'creator_name': policy.creator.username if policy.creator else '관리자',
                    'created_at': policy.created_at.strftime('%Y-%m-%d'),
                    'policy_description': policy.description or '설명 없음'
                }
            except WhiteListPolicies.DoesNotExist:
                pass  
        
        return JsonResponse({'status': 'success', 'data': data})
    except PacketDetectionLogs.DoesNotExist:
        return JsonResponse({'status': 'error', 'message': '로그를 찾을 수 없습니다.'}, status=404)


@login_required
def detection_log_view(request):
    """
    ThreatLens 패킷 탐지 로그 목록 조회 뷰 (전용 필터 함수 사용)
    """
    # 1. 로그 전용 검색 필드 매핑 (icontains 여부는 함수 내부 로직이 판단)
    LOG_SEARCH_FIELDS = {
        'log_id': 'log_id',
        'src_ip': 'src_ip',
        'dst_ip': 'dst_ip',
        'src_port': 'src_port',
        'dst_port': 'dst_port',
        'protocol': 'protocol',
        'matched_type': 'matched_type',     # 1: 화이트, 2: 블랙, 3: AI
        'action_taken': 'action_taken',     # 1: 안전, 2: 경고, 3: 차단
        'policy_id': 'policy_id',
        'domain': 'domain',
    }

    # 2. 로그 전용 필터링 함수 적용 (정렬까지 포함됨)
    queryset = get_log_filtered_queryset(request, PacketDetectionLogs, LOG_SEARCH_FIELDS)
    
    # 3. 추가 필터링: 탐지 일시 범위 (detected_at 기준)
    date_range = request.GET.get('date_range', '').strip()
    if date_range:
        try:
            if ' - ' in date_range:
                dates = [d.strip() for d in date_range.split(' - ')]
                start_dt = datetime.combine(parse_date(dates[0]), time.min)
                end_dt = datetime.combine(parse_date(dates[1]), time.max)
                queryset = queryset.filter(detected_at__range=(start_dt, end_dt))
            else:
                dt = parse_date(date_range)
                if dt:
                    queryset = queryset.filter(detected_at__date=dt)
        except (ValueError, TypeError):
            pass

    # 4. 추가 필터링: AI 점수 범위 (최소 점수 이상)
    min_score = request.GET.get('min_ai_score')
    if min_score:
        try:
            queryset = queryset.filter(ai_score__gte=float(min_score))
        except ValueError:
            pass

    # 5. 페이징 처리
    paginator = Paginator(queryset, 20)
    page_obj = paginator.get_page(request.GET.get('page'))

    # 6. 템플릿 전달 데이터 구성
    context = {
        'page_obj': page_obj,
        'MATCHED_TYPE_MAP': {1: '화이트', 2: '블랙', 3: 'AI'},
        'ACTION_MAP': {1: '안전', 2: '경고', 3: '차단'},
        'PROTOCOL_MAP': {6: 'TCP', 17: 'UDP', 1: 'ICMP', 58: 'ICMPv6'},
        
        # 상태 유지용 데이터 (request.GET 그대로 넘겨주면 템플릿에서 편리함)
        'params': request.GET,
        # 만약 policy_id로 넘어왔다면 search_type을 강제로 매칭시켜 UI 유지
        'search_type': 'policy_id' if request.GET.get('policy_id') else request.GET.get('search_type', ''),
        'search_keyword': request.GET.get('policy_id') or request.GET.get('search_keyword', ''),
    }
    # AJAX 분기 처리 ---
    if request.headers.get('x-requested-with') == 'XMLHttpRequest':
        # AJAX 요청 시 테이블 내용만 포함된 별도 템플릿 반환
        return render(request, 'threat_logs/_log_table.html', context)
    
    # 일반 요청 시 전체 페이지 반환
    return render(request, 'threat_logs/log_list.html', context)



def get_log_filtered_queryset(request, model_class, search_fields):
    """
    네트워크 로그(PacketDetectionLogs) 전용 동적 필터링 함수
    """
    # 1. 기본 쿼리셋 (로그는 관계 모델이 없으므로 select_related 생략)
    # detected_at 기준으로 최신순 정렬
    queryset = model_class.objects.all().order_by('-detected_at')

    # 2. 동적 필터링 (로그 데이터 특성 반영)
    for param_name, db_col in search_fields.items():
        val = request.GET.get(param_name, '').strip()
        # 값이 없거나 'all'이면 무시
        if not val or val.lower() in ['all', 'none']:
            continue
        
        # 하단에서 별도 처리하므로 루프에서 건너뛰기
        if param_name == 'policy_id':
            continue
                    
        # a. 숫자형 컬럼 (정수/코드값) -> 완전 일치(Exact)
        # 스키마의 bigint, int, tinyint 컬럼들
        if param_name in ['log_id', 'src_port', 'dst_port', 'protocol', 'matched_type', 'action_taken']:
            queryset = queryset.filter(**{db_col: val})

        # b. IP 주소 -> 시작 부분 일치(istartswith)
        # varchar(45)이지만 네트워크 대역 검색을 위해 시작 부분 일치 권장
        elif param_name in ['src_ip', 'dst_ip']:
            queryset = queryset.filter(**{f"{db_col}__istartswith": val})

        # c. 문자열 및 텍스트 -> 부분 일치(icontains)
        # varchar(512), text 컬럼들
        elif param_name in ['domain', 'request_url', 'description']:
            queryset = queryset.filter(**{f"{db_col}__icontains": val})
    
    # 3. 정책 ID (policy_id) 특수 처리 ---
    policy_val = request.GET.get('policy_id', '').strip()
    if policy_val and policy_val.lower() not in ['all','none']:
        # 'unmatched'라고 입력했거나 실제 빈 값을 찾는 경우
        if policy_val.lower() in ['unmatched', 'empty', 'null']:
                queryset = queryset.filter(Q(policy_id__isnull=True) | Q(policy_id=''))
        else:
            # 대소문자 구분 없이 정확히 일치하는 ID 검색 (iexact)
            queryset = queryset.filter(policy_id=policy_val)
                
    #4. ai_score 점수 구간 필터링 (ai_score decimal(3,2) 대응)
    min_val = request.GET.get('min_ai_score','').strip() # 예: 0.5
    max_val = request.GET.get('max_ai_score','').strip() # 예: 0.9
    try: 
        # 실제 테이블 컬럼인 'ai_score'를 대상으로 필터 적용
        if min_val:
            # SQL: WHERE ai_score >= 0.5
            queryset = queryset.filter(ai_score__gte=float(min_val))

        if max_val:
            # SQL: WHERE ai_score <= 0.9
            queryset = queryset.filter(ai_score__lte=float(max_val))
    except(ValueError, TypeError):
        pass
    
    # 5. 날짜 범위 필터링 (detected_at: datetime(6))
    date_range = request.GET.get('date_range', '').strip()
    if date_range:
        try:
            if ' - ' in date_range:
                s, e = date_range.split(' - ')
                queryset = queryset.filter(
                    detected_at__range=(
                        datetime.combine(parse_date(s), time.min),
                        datetime.combine(parse_date(e), time.max)
                    )
                )
            else:
                dt = parse_date(date_range)
                if dt:
                    queryset = queryset.filter(detected_at__date=dt)
        except (ValueError, TypeError, AttributeError):
            pass

    return queryset


@login_required
@transaction.atomic
def add_blacklist_from_log(request):
    """
    탐지 로그 데이터를 기반으로 블랙리스트 정책을 신규 등록하는 함수
    (경우의 수 반영: AI 탐지 시 source=2, 그 외 1)
    """
    if request.method == "POST":
        # 1. 로그 모달에서 넘어온 원본 데이터 추출
        log_id = request.POST.get('log_id')
        p_domain = request.POST.get('domain', '').strip()
        p_url = request.POST.get('url', '').strip()
        m_type = request.POST.get('matched_type') # 1(White) 또는 3(AI)
        old_policy_id = request.POST.get('policy_id')
        
        # AJAX 여부 판별
        is_ajax = request.headers.get('X-Requested-With') == 'XMLHttpRequest' or \
                 'application/json' in request.headers.get('Accept', '')
                 
        # 2. 비즈니스 로직에 따른 필드값 결정
        short_url = (p_url[:27] + '...') if len(p_url) > 30 else p_url
        # 관리자가 직접 선택
        p_danger = int(request.POST.get('danger_level', 2)) # 관리자의 선택 (1:경고, 2:차단)
        
        # 경우의 수 판단을 위한 로그 상태값
        m_type = int(request.POST.get('matched_type', 3)) # 1:화이트, 2:블랙, 3:AI
        action = int(request.POST.get('action_taken', 1)) # 1:안전, 2:경고, 3:차단
        
        # [경우의 수 반영] AI 탐지(3) 결과로 등록할 때만 source=2(AI) 부여
        p_source = 2 if m_type == 3 else 1
        
        # 3. 정책 이름 생성 (예: A0312173005 - AI/3월12일/17시30분05초)
        # 3(AI) -> 'A', 2(Black) -> 'B', 그 외(White 등) -> 'L'(Log)
        # A: AI 탐지 기반, B: 기존 블랙리스트 강화 기반
        prefix = "A" if m_type == 3 else "B" if m_type == 2 else "L"
        # 날짜를 %m%d(4자리) + %H%M%S(6자리)로 조합하여 짧지만 중복 가능성을 최소화
        auto_name = f"{prefix}{datetime.now().strftime('%m%d%H%M%S')}"
        
        p_name = request.POST.get('policy_name', '').strip() or auto_name
        
        try:
            # 4. 데이터 저장
            # policy_id는 DB 트리거가 처리하므로 생략
            BlackListPolicies.objects.create(
                # 1. 필수 및 고유값 (반드시 필요)
                policy_id=None,  # DB에 NULL을 보내 트리거를 확실히 작동시킴
                policy_name=p_name,
                domain=p_domain if p_domain else None,
                
                # 2. 비즈니스 로직상 중요한 설정 (디폴트가 있어도 명시 권장)
                is_apply=1,          # 적용 상태
                is_temporary=0,      # 로그 기반은 영구 차단으로 설정
                danger_level=p_danger,      # 2: 차단
                created_source=p_source,    # 2: AI/시스템 탐지 (관리자 직접 등록과 구분)
                category='탐지 로그',
                
                # 3. 사용자 정보 (NOT NULL 제약조건 대비)
                creator_id=request.user.id,
                updator_id=request.user.id, # 최초 등록 시엔 등록자와 동일하게 설정
                
                # 4. 내용
                # 줄바꿈 {{ policy.description|linebreaksbr }} 이렇게 해야 적용되서 화면에 보인다. 
                # 또는 css <td style="white-space: pre-line;">{{ policy.description }}</td>
                description=(
                    f"[로그 기반(log_id : {log_id}) 등록]\n"
                    f"- 탐지 유형: {'AI 탐지' if m_type==3 else '기존 블랙리스트 매칭'}\n"
                    f"- 탐지 URL: {short_url}\n"
                    f"- 탐지 액션: {'차단' if action==3 else '경고' if action==2 else '안전'}"
                ) 
                
                # [제외 필드] 
                # created_at, updated_at: auto_now 옵션으로 자동 처리
                # expired_at, time_zone, regex_pattern: null=True 이므로 생략
            )
            
            # 5. 기존 화이트리스트 정책이 있었다면 비활성화
            is_whitelist_converted = False
            if m_type == '1' and old_policy_id:
                WhiteListPolicies.objects.filter(policy_id=old_policy_id).update(
                    is_apply=WhiteListPolicies.STATUS.DELETED,
                    description=f"[{datetime.now()}] 블랙리스트로 이동됨 (Log: {log_id})"
                )
                is_whitelist_converted = True
            # 6. 엔진에 정책 업데이트 알림 (트랜잭션 커밋 후 실행 예약)
            signal_policy_update()
            
            # 7. 응답 메시지 구성
            msg = f"정책 '{p_name}'이(가) 블랙리스트에 {'차단' if p_danger==2 else '경고'} 수준으로 등록되었습니다."
            if is_whitelist_converted:
                msg += f" (기존 화이트리스트 {old_policy_id} 비활성화)"
            # 8. 최종 응답 처리 (AJAX와 일반 요청 구분)
            if is_ajax:
                return JsonResponse({'status': 'success', 'message': msg, 'log_id': log_id})
                
                
            messages.success(request, msg)    
            return redirect('threat_logs:log_list')
            
        except Exception as e:
            err_msg = f"블랙리스트 등록 중 오류 발생: {str(e)}"
            if is_ajax:
                return JsonResponse({'status': 'error', 'message': err_msg}, status=400)
            
            messages.error(request, err_msg)
            return redirect('threat_logs:log_list')

    # 처리가 끝나면 다시 로그 목록 페이지로 리다이렉트
    return redirect('threat_logs:log_list')


@login_required
@transaction.atomic
def add_whitelist_from_log(request):
    """
    탐지 로그 데이터를 기반으로 화이트리스트 정책을 신규 등록
    """
    if request.method == "POST":
        log_id = request.POST.get('log_id')
        p_domain = request.POST.get('domain', '').strip()
        m_type = request.POST.get('matched_type') # 2(Black) 또는 3(AI)
        old_policy_id = request.POST.get('policy_id') # 블랙리스트 매칭 시 존재
        
        is_ajax = request.headers.get('X-Requested-With') == 'XMLHttpRequest' or \
                 'application/json' in request.headers.get('Accept', '')      
        
        
        # 도메인이 없으면 화이트리스트 등록 불가 (정책상 중요)
        if not p_domain:
            messages.error(request, "도메인 정보가 없는 로그는 화이트리스트에 등록할 수 없습니다.")
            if is_ajax: return JsonResponse({'status': 'error', 'message': err_msg}, status=400)
            return redirect('threat_logs:log_list')

        # 설명 문구 동적 생성
        if m_type == '2':
            desc = f"[블랙→화이트 전환] 기존 정책({old_policy_id}) 오탐 처리\n- 로그 ID: {log_id}"
        else:
            desc = f"[AI 분석 기반 등록] 점수: {request.POST.get('ai_score')}\n- 로그 ID: {log_id}" 

        # 자동 이름 생성 (W + 날짜조합)
        auto_name = f"W{datetime.now().strftime('%m%d%H%M%S')}"
        p_name = request.POST.get('policy_name', '').strip() or auto_name

        try:
            WhiteListPolicies.objects.create(
                # policy_id=None,
                policy_name=p_name,
                domain=p_domain,
                is_apply=1, # 적용
                creator_id=request.user.id,
                updator_id=request.user.id,
                description=desc
            )
            # 기존 블랙리스트 정책 미적용(비활성화) 처리 (이력 관리)
            if m_type == '2' and old_policy_id:                
                BlackListPolicies.objects.filter(policy_id=old_policy_id).update(
                    is_apply=BlackListPolicies.STATUS.DELETED,
                    description=f"[{datetime.now()}] 화이트리스트로 이동됨 (Log: {log_id})"
                )
                
            signal_policy_update()
            
            msg = f"도메인 '{p_domain}'이(가) 화이트리스트에 등록되었습니다."
            
            if is_ajax:
                return JsonResponse({'status': 'success', 'message': msg, 'log_id': log_id})
            
            messages.success(request, msg)
            return redirect('threat_logs:log_list')
            
        except Exception as e:
            err_msg = f"오류 발생: {str(e)}"
            if is_ajax: return JsonResponse({'status': 'error', 'message': err_msg}, status=400)
            messages.error(request, err_msg)
            return redirect('threat_logs:log_list')
    
    return redirect('threat_logs:log_list')




@login_required
def export_logs(request):
    """
    탐지 로그 전체 컬럼 내보내기 (CSV/Excel)
    """
    # 0. 로그 전용 검색 필드 구성 (필터 함수와 동일하게)
    LOG_SEARCH_FIELDS = {
        'log_id': 'log_id',
        'src_ip': 'src_ip',
        'dst_ip': 'dst_ip',
        'src_port': 'src_port',
        'dst_port': 'dst_port',
        'protocol': 'protocol',
        'matched_type': 'matched_type',
        'action_taken': 'action_taken',
        'policy_id': 'policy_id',
        'domain': 'domain',
    }
    # 1. 체크박스 선택 여부 확인 (log_id)
    selected_ids = request.GET.get('selected_ids')
    filename_suffix = ""
    
    if selected_ids:
        # 선택된 로그만 필터링
        id_list = [id.strip() for id in selected_ids.split(',') if id.strip()]
        queryset = PacketDetectionLogs.objects.filter(log_id__in=id_list)
    else:
        # 선택된 게 없으면 현재 필터링된 전체 목록 , 검색어가 없으면 '전체 목록'을 자동으로 가져옴
        # 사용자가 입력한 검색어, 날짜 범위, AI 점수 필터가 모두 담긴 request를 다시 전달
        queryset = get_log_filtered_queryset(request, PacketDetectionLogs, LOG_SEARCH_FIELDS)

    # 너무 많은 데이터가 한꺼번에 추출되어 서버가 뻗는 것을 방지 (예: 최대 3만건)
    if not selected_ids:
        # count()는 쿼리를 실제로 실행하지 않아 성능에 유리합니다.
        if queryset.count() > 30000:
            queryset = queryset[:30000]
            filename_suffix = "_top30000"
    
    file_format = request.GET.get('format', 'csv')

    # 2. 모든 컬럼 매핑 로직
    def log_mapper(item):
        # 시간대 변환 (KST)
        local_detected_at = timezone.localtime(item.detected_at).strftime('%Y-%m-%d %H:%M:%S') if item.detected_at else '-'
        
        # 숫자형 상태값 텍스트 변환
        matched_map = {1: "화이트", 2: "블랙", 3: "AI"}
        action_map = {1: "안전", 2: "경고", 3: "차단"}
        protocol_map = {6: "TCP", 17: "UDP"}

        return [
            item.log_id,
            local_detected_at,
            item.src_ip,
            item.dst_ip,
            item.src_port,
            item.dst_port,
            protocol_map.get(item.protocol, item.protocol), # 6/17 외에는 번호 그대로 표시
            item.ttl,
            matched_map.get(item.matched_type, item.matched_type),
            item.policy_id or '-',
            action_map.get(item.action_taken, item.action_taken),
            item.ai_version or '-',
            item.ai_score if item.ai_score is not None else '-',
            item.threshold if item.threshold is not None else '-',
            item.domain,
            item.request_url,
            item.src_mac,
            item.dst_mac,
            item.description or '-'
        ]

    # 3. 공통 내보내기 함수 호출
    return export_to_response(
        queryset=queryset,
        user=request.user,
        file_format=file_format,
        filename=f"ThreatLens_Logs_{timezone.now().strftime('%Y%m%d')}{filename_suffix}",
        header_row=[
            '로그ID', '탐지시간', '출발지IP', '목적지IP', '출발지PORT', '목적지PORT', 
            '프로토콜', 'TTL', '매칭타입', '정책ID', '조치사항', 'AI버전', 
            'AI스코어', '임계값', '도메인', 'URL', '출발지MAC', '목적지MAC', '메모'
        ],
        mapping_func=log_mapper
    )