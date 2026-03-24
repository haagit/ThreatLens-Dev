from django.shortcuts import render, redirect
from django.core.paginator import Paginator
import csv
from django.http import HttpResponse, JsonResponse
from .models import WhiteListPolicies # 실제 프로젝트 모델 클래스
from django.contrib.auth.decorators import login_required
import logging
from django.contrib import messages # 메시지 알림용
from django.contrib.auth.models import User
from django.db import transaction # 트랜잭션 추가

from .nouse_util import export_to_response

# 코드 가독성을 위해 별칭(Alias) 사용
STATUS = WhiteListPolicies.Status

logger = logging.getLogger(__name__)


# 중복체크 API
def check_domain_duplicate(request):
    domain = request.GET.get('domain', '').strip()
    exclude_id = request.GET.get('exclude_id', '').strip() # 수정 시 본인 ID
    
    # 1) 기본 쿼리: 동일한 도메인이면서 삭제되지 않은(is_apply >= 0) 정책 조회
    query = WhiteListPolicies.objects.filter(domain=domain).exclude(is_apply=STATUS.DELETED)
    
    # 2) exclude_id가 넘어온 경우 (수정 모드), 해당 정책 ID는 결과에서 제외
    if exclude_id:
        query = query.exclude(policy_id=exclude_id)
    
    exists = query.exists()
    
    return JsonResponse({'is_duplicate': exists})



# 필터링 로직을 함수로 분리
def get_filtered_whitelist_queryset(request):
    
    search_policy_id = request.GET.get('policy_id', '').strip()
    search_policy_name = request.GET.get('policy_name', '').strip()
    search_domain = request.GET.get('domain', '').strip()
    search_is_apply = request.GET.get('is_apply_search', 'all')
    search_creator = request.GET.get('creator', 'all') # 'role' 대신 'creator'
    selected_ids_str = request.GET.get('selected_ids', '').strip()
    
    # select_related로 성능 최적화 유저정보한번에 가져옴
    queryset = WhiteListPolicies.objects.select_related('creator', 'updator').all().order_by('-created_at')

    # 적용 여부 필터
    # [케이스 A] 체크박스로 선택된 항목이 있는 경우 -> 해당 항목만 즉시 반환
    if selected_ids_str:
        id_list = [id.strip() for id in selected_ids_str.split(',') if id.strip()]
        queryset = queryset.filter(policy_id__in=id_list)
    # [케이스 B] 선택된 항목이 없는 경우 -> 기존 검색 필터 적용
    else:
        if search_creator != 'all':
            queryset = queryset.filter(creator__username=search_creator)
        
        if search_is_apply == 'all':
            queryset = queryset.exclude(is_apply=STATUS.DELETED)
        elif search_is_apply == str(STATUS.DELETED):
            queryset = queryset.filter(is_apply=STATUS.DELETED)
        else:
            queryset = queryset.filter(is_apply=search_is_apply)

        # 검색어 필터
        if search_policy_id:
            queryset = queryset.filter(policy_id__icontains=search_policy_id)
        if search_policy_name:
            queryset = queryset.filter(policy_name__icontains=search_policy_name)
        if search_domain:
            queryset = queryset.filter(domain__icontains=search_domain)
        
    # 전체 사용자 목록 (드롭다운용)
    all_users = User.objects.all().values_list('username', flat=True)
    return queryset, {
        'search_policy_id': search_policy_id,
        'search_policy_name': search_policy_name,
        'search_domain': search_domain,
        'search_is_apply': search_is_apply,
        'all_users': all_users,
        'STATUS': STATUS,
    }

@login_required
@transaction.atomic # 데이터 안전을 위해 트랜잭션 적용
def whitelist_view(request):
    if request.method == "POST":
        action_mode = request.POST.get('action_mode')
        p_id = request.POST.get('policy_id')
        p_name = request.POST.get('policy_name', '').strip()
        p_domain = request.POST.get('domain', '').strip()
        p_memo = request.POST.get('description', '').strip()
        
        # 데이터 타입 안전하게 형변환
        try:
            p_is_apply = int(request.POST.get('is_apply', STATUS.ACTIVE))
        except (ValueError, TypeError):
            p_is_apply = STATUS.ACTIVE

        # [1] 삭제 및 복구 로직 (기존과 동일하되 notify 추가)
        try:
            duplicate_check = WhiteListPolicies.objects.exclude(is_apply=STATUS.DELETED).filter(domain=p_domain)
            
            if action_mode == 'delete':
                policy = WhiteListPolicies.objects.get(policy_id=p_id)
                if policy.is_apply == STATUS.DELETED:
                    policy.delete()
                    messages.success(request, f"정책 {p_id}가 영구 삭제되었습니다.")
                else:
                    policy.is_apply = STATUS.DELETED
                    policy.updator = request.user
                    policy.save()
                    messages.success(request, f"정책 {p_id}가 삭제 대기 상태로 변경되었습니다.")
                    
                # notify_engine() # C 엔진에 알림 (필요시 호출)
                return redirect('policy:whitelist')

            elif action_mode == 'restore':
                policy = WhiteListPolicies.objects.get(policy_id=p_id)
                policy.is_apply = STATUS.ACTIVE
                policy.updator = request.user
                policy.save()
                messages.success(request, "정책이 성공적으로 복구되었습니다.")
                # notify_engine()
                return redirect('policy:whitelist')

            # [2] 등록 및 수정 로직 (중복 체크 보완)
            # 현재 활성화된 정책 중 도메인이 겹치는지 확인            
            elif action_mode == 'edit' and p_id:
                # [수정 모드] 본인을 제외하고 중복 검사
                if duplicate_check.exclude(policy_id=p_id).exists():
                    messages.error(request, "⚠️ 이미 등록된 도메인입니다.")
                    return redirect('policy:whitelist')
                
                policy = WhiteListPolicies.objects.get(policy_id=p_id)
                policy.policy_name = p_name
                policy.domain = p_domain
                policy.description = p_memo
                policy.is_apply = p_is_apply
                policy.updator = request.user
                policy.save()
                messages.success(request, "정책이 수정되었습니다.")
            # [3] 등록 모드 (p_id가 없을 때)
            else:
                if duplicate_check.exists():
                    messages.error(request, f"⚠️ 등록 실패: '{p_domain}'은(는) 이미 존재합니다.")
                    return redirect('policy:whitelist')
                else:
                    WhiteListPolicies.objects.create(
                        policy_name=p_name, domain=p_domain, description=p_memo,
                        creator=request.user, updator=request.user, is_apply=p_is_apply
                    )
                    messages.success(request, "새로운 화이트 리스트 정책이 등록되었습니다.")
            
            # 모든 변경 성공 시 C 엔진에 신호 전달 (가정)
            # notify_engine() 

        except WhiteListPolicies.DoesNotExist:
            messages.error(request, "존재하지 않는 정책입니다.")
            logger.error(f"[POLICY_ERROR] ID {p_id} not found")

        return redirect('policy:whitelist')

    # GET 조회 로직
    queryset, context = get_filtered_whitelist_queryset(request)
    
    paginator = Paginator(queryset, 10) 
    page_number = request.GET.get('page')
    context['page_obj'] = paginator.get_page(page_number)
    context['search_role'] = request.GET.get('role', 'all') # 누락 방지

    return render(request, 'policy/whitelist.html', context)


@login_required
def whitelist_export(request):
    # 1. 기존 필터 로직 그대로 사용
    queryset, _ = get_filtered_whitelist_queryset(request)
    file_format = request.GET.get('format', 'csv')

    # 2. 화이트리스트 데이터에 맞는 매핑 함수 정의
    def whitelist_mapper(item):
        return [
            item.policy_id, 
            item.policy_name, 
            item.domain, 
            item.get_is_apply_display(), 
            item.creator.username if item.creator else '-', 
            item.updator.username if item.updator else '-',
            item.created_at.strftime('%Y-%m-%d')
        ]

    # 3. 공통 함수 호출
    return export_to_response(
        queryset=queryset,
        user=request.user,
        file_format=file_format,
        filename="threatlens_whitelist",
        header_row=['정책ID', '정책이름', '허용도메인', '적용여부', '등록자', '수정자', '등록일'],
        mapping_func=whitelist_mapper
    )



# @login_required # 내보내기도 권한 체크 추가
# def whitelist_export(request):
#     queryset, _ = get_filtered_whitelist_queryset(request)
    
#     file_format = request.GET.get('format', 'csv')

#     logger.info(f"[POLICY_EXPORT] User: {request.user} | Format: {file_format}")

#     if file_format == 'txt':
#         response = HttpResponse(content_type='text/plain; charset=utf-8')
#         response['Content-Disposition'] = 'attachment; filename="threatlens_whitelist.txt"'
#         lines = ["=== ThreatLens Whitelist Report ===\n", f"Exported by: {request.user}\n", "-"*50 + "\n"]
#         for item in queryset:
#             # status = "적용" if item.is_apply == 1 else "미적용" if item.is_apply == 0 else "삭제됨"
#             lines.append(f"[{item.policy_id}] {item.policy_name} | Domain: {item.domain} | Status: {item.get_is_apply_display()}\n")
#         response.write("".join(lines).encode('utf-8'))
#         return response
#     else:
#         response = HttpResponse(content_type='text/csv')
#         response['Content-Disposition'] = 'attachment; filename="threatlens_whitelist.csv"'
#         response.write(u'\ufeff'.encode('utf8'))
#         writer = csv.writer(response)
#         writer.writerow(['정책ID', '정책이름', '허용도메인', '적용여부', '등록자', '수정자', '등록일'])
#         for item in queryset:
#             # status = "적용" if item.is_apply == 1 else "미적용" if item.is_apply == 0 else "삭제됨"
#             writer.writerow([item.policy_id, 
#                              item.policy_name, 
#                              item.domain, 
#                              item.get_is_apply_display(), 
#                              item.creator.username if item.creator else '-', 
#                              item.updator.username if item.updator else '-',
#                              item.created_at.strftime('%Y-%m-%d')])
#         return response

