from django.shortcuts import render, redirect
from django.core.paginator import Paginator
from django.contrib.auth.decorators import login_required
from django.db import transaction
from django.contrib import messages
import logging
from django.http import JsonResponse
from django.contrib.auth.models import User
from ..models import WhiteListPolicies
from .utils import export_to_response, get_generic_filtered_queryset, signal_policy_update
from django.utils import timezone
from django.contrib.admin.models import LogEntry, ADDITION, CHANGE, DELETION
from django.contrib.contenttypes.models import ContentType
from django.utils.dateparse import parse_date
from datetime import datetime, time

logger = logging.getLogger(__name__)
STATUS = WhiteListPolicies.Status

# 공통 검색 필드 정의 (수정 시 여기만 고치면 됨)
WHITELIST_SEARCH_FIELDS = {
    'policy_id': 'policy_id',
    'policy_name': 'policy_name',
    'domain': 'domain',
    'is_apply_search': 'is_apply',
    # HTML의 name="creator"와 DB 필드 경로 연결. 
    # 문자열 비교 위해 creator__username 사용
    # (creator:숫자로 저장됨, __user:creator와 연결된 User테이블 이동해서 실제 아이디 문자를 찾음)
    'creator': 'creator__username', 
}


@login_required
def check_domain_duplicate(request):
    """
    도메인 중복 여부를 실시간으로 체크하는 API (Whitelist 전용)
    """
    domain = request.GET.get('domain', '').strip()
    # 수정 모드일 때 본인 ID를 제외하기 위해 'policy_id'를 받음
    p_id = request.GET.get('policy_id', '').strip() 
    
    if not domain:
        return JsonResponse({'is_duplicate': False})

    # 1) 기본 쿼리: 동일 도메인이면서 삭제되지 않은 상태(-1 아님) 조회
    query = WhiteListPolicies.objects.filter(domain=domain).exclude(is_apply=STATUS.DELETED)
    
    # 2) 수정 모드인 경우, 현재 수정 중인 정책 ID는 중복 검사에서 제외
    if p_id:
        query = query.exclude(policy_id=p_id)
    
    exists = query.exists()
    
    return JsonResponse({'is_duplicate': exists})


@login_required
@transaction.atomic
def whitelist_view(request):
    # 1. POST 요청 처리
    if request.method == "POST":
        action_mode = request.POST.get('action_mode')
        p_id = request.POST.get('policy_id')
        p_name = request.POST.get('policy_name', '').strip()
        p_domain = request.POST.get('domain', '').strip()
        p_memo = request.POST.get('description', '').strip()
        content_type = ContentType.objects.get_for_model(WhiteListPolicies)
        
        try:
            p_is_apply = int(request.POST.get('is_apply', STATUS.ACTIVE))
        except (ValueError, TypeError):
            p_is_apply = STATUS.ACTIVE

        try:
            
            if action_mode == 'delete':
                policy = WhiteListPolicies.objects.get(policy_id=p_id)
                if policy.is_apply == STATUS.DELETED:
                    obj_repr = f"{policy.policy_name} ({policy.domain})"
                    policy.delete()
                    LogEntry.objects.log_action(
                        user_id=request.user.id,
                        content_type_id=content_type.pk,
                        object_id=p_id,
                        object_repr=obj_repr,
                        action_flag=DELETION,
                        change_message="데이터베이스에서 영구 삭제됨"
                    )
                    messages.success(request, f"정책 {p_id}가 영구 삭제되었습니다.")
                else:
                    policy.is_apply = STATUS.DELETED
                    policy.updator_id = request.user.id
                    policy.save()
                    LogEntry.objects.log_action(
                        user_id=request.user.id,
                        content_type_id=content_type.pk,
                        object_id=policy.pk,
                        object_repr=policy.policy_name,
                        action_flag=CHANGE,
                        change_message="상태 변경: 삭제 대기"
                    )
                    messages.success(request, f"정책 {p_id}가 삭제 대기 상태로 변경되었습니다.")

            elif action_mode == 'restore':
                policy = WhiteListPolicies.objects.get(policy_id=p_id)
                policy.is_apply = STATUS.ACTIVE
                policy.updator_id = request.user.id
                policy.save()
                LogEntry.objects.log_action(
                    user_id=request.user.id,
                    content_type_id=content_type.pk,
                    object_id=policy.pk,
                    object_repr=policy.policy_name,
                    action_flag=CHANGE,
                    change_message="정책 복구: 적용 중"
                )
                messages.success(request, "정책이 성공적으로 복구되었습니다.")

            # --- 수정(Edit) 로직 ---
            elif action_mode == 'edit' and p_id:
                # 1. 중복 검사: 자기 자신(p_id)은 제외하고, 다른 정책 중 도메인이나 이름이 겹치는지 확인
                domain_dup = WhiteListPolicies.objects.exclude(policy_id=p_id).exclude(is_apply=STATUS.DELETED).filter(domain=p_domain).exists()
                name_dup = WhiteListPolicies.objects.exclude(policy_id=p_id).exclude(is_apply=STATUS.DELETED).filter(policy_name=p_name).exists()

                if domain_dup:
                    messages.error(request, f"⚠️ 수정 실패: 도메인 '{p_domain}'이(가) 이미 사용 중입니다.")
                elif name_dup:
                    messages.error(request, f"⚠️ 수정 실패: 정책 이름 '{p_name}'이(가) 이미 사용 중입니다.")
                else:
                    # 2. 업데이트 수행
                    try:
                        policy = WhiteListPolicies.objects.get(policy_id=p_id)
                        policy.policy_name = p_name
                        policy.domain = p_domain
                        policy.description = p_memo
                        policy.is_apply = p_is_apply
                        policy.updator_id = request.user.id  # _id 사용
                       
                        policy.save()
                        memo_log = p_memo if p_memo else "메모 없음"
                        LogEntry.objects.log_action(
                            user_id=request.user.id,
                            content_type_id=ContentType.objects.get_for_model(policy).pk,
                            object_id=policy.pk,
                            object_repr=policy.policy_name,
                            action_flag=CHANGE,
                            change_message=f"정책 정보 수정 (도메인: {p_domain}, 상태: {p_is_apply}, 메모: {memo_log})"
                        )
                        messages.success(request, "정책이 성공적으로 수정되었습니다.")
                    except WhiteListPolicies.DoesNotExist:
                        messages.error(request, "수정하려는 정책을 찾을 수 없습니다.")
            
            # --- 신규 등록(Create) 로직 ---
            else:
                # 삭제되지 않은 정책 중 중복 확인
                domain_dup = WhiteListPolicies.objects.exclude(is_apply=-1).filter(domain=p_domain).exists()
                name_dup = WhiteListPolicies.objects.exclude(is_apply=-1).filter(policy_name=p_name).exists()

                if domain_dup:
                    messages.error(request, f"⚠️ 등록 실패: 도메인 '{p_domain}'이(가) 이미 존재합니다.")
                elif name_dup:
                    messages.error(request, f"⚠️ 등록 실패: 정책 이름 '{p_name}'이(가) 이미 존재합니다.")
                else:
                    new_policy = WhiteListPolicies.objects.create(
                        #policy_id=None,
                        policy_name=p_name, 
                        domain=p_domain, 
                        description=p_memo,
                        is_apply=p_is_apply,
                        creator_id=request.user.id, 
                        updator_id=request.user.id
                    )
                    LogEntry.objects.log_action(
                        user_id=request.user.id,
                        content_type_id=content_type.pk,
                        object_id=new_policy.pk,
                        object_repr=new_policy.policy_name,
                        action_flag=ADDITION,
                        change_message="새 화이트리스트 정책 등록"
                    )
                    messages.success(request, "새로운 화이트 리스트 정책이 등록되었습니다.")
            
            # 모든 처리가 성공적으로 끝난 직후 (트랜잭션 커밋 예약)
            if action_mode in ['add', 'edit', 'delete', 'restore']:
                signal_policy_update()
                
        except WhiteListPolicies.DoesNotExist:
            messages.error(request, "존재하지 않는 정책입니다.")
            logger.error(f"[POLICY_ERROR] ID {p_id} not found")
        except Exception as e:
            messages.error(request, f"오류 발생: {str(e)}")
            logger.error(f"[WHITLIST_ERROR] {str(e)}")
            
        # AJAX(fetch) 요청인지 확인
        is_ajax = request.headers.get('X-Requested-With') == 'XMLHttpRequest' or \
                  'application/json' in request.headers.get('Accept', '')

        # 현재까지 쌓인 마지막 메시지 가져오기 (성공/에러 메시지 전달용)
        storage = messages.get_messages(request)
        last_msg = ""
        is_success = True
        for message in storage:
            last_msg = message.message
            if message.level == messages.ERROR:
                is_success = False

        # 요청 방식에 따른 응답 분기
        if is_ajax:
            return JsonResponse({
                'status': 'success' if is_success else 'error',
                'message': last_msg,
                'log_id': request.POST.get('log_id')  # JS에서 UI 업데이트 시 참조할 ID
            }, status=200 if is_success else 400)      

        return redirect('policy:whitelist')

    # 2. GET 요청 처리 (조회)
    query_params = request.GET.copy()
    date_range = query_params.pop('date_range', [None])[0]
    queryset = get_generic_filtered_queryset(request, WhiteListPolicies, WHITELIST_SEARCH_FIELDS)
    queryset = queryset.select_related('creator', 'updator').order_by('-policy_id')
    
    # 등록일 범위 필터 추가 (블랙리스트와 동일한 로직)
      
    if date_range:
        date_range = date_range.strip()
        try:
            if ' - ' in date_range:
                dates = [d.strip() for d in date_range.split(' - ')]
                if len(dates) == 2:
                    start_date = parse_date(dates[0])
                    end_date = parse_date(dates[1])
            else:
                # 단일 날짜 검색
                start_date = end_date = parse_date(date_range)

            if start_date and end_date:
                # 00:00:00 ~ 23:59:59 범위로 검색하여 누락 방지
                start_dt = datetime.combine(start_date, time.min)
                end_dt = datetime.combine(end_date, time.max)
                queryset = queryset.filter(created_at__range=(start_dt, end_dt))
        except (ValueError, TypeError):
            pass   
    
    paginator = Paginator(queryset, 10)
    page_obj = paginator.get_page(request.GET.get('page'))
    all_users = User.objects.all().filter(is_active=True).values_list('username', flat=True).order_by('username')

    context = {
        'page_obj': page_obj,
        'STATUS': STATUS,
        'all_users': list(all_users),
        'search_policy_id': request.GET.get('policy_id', ''),
        'search_policy_name': request.GET.get('policy_name', ''),
        'search_domain': request.GET.get('domain', ''),
        'search_is_apply': request.GET.get('is_apply', 'all'),
        'search_creator': request.GET.get('creator', 'all'),
        'search_date_range': date_range,
    }
    return render(request, 'policy/whitelist.html', context)



@login_required
def whitelist_export(request):
    # 1. 체크박스 선택 여부 확인
    selected_ids = request.GET.get('selected_ids')
    if selected_ids:
        # 선택된 ID가 있으면 해당 ID들만 필터링
        id_list = [id.strip() for id in selected_ids.split(',') if id.strip()]
        queryset = WhiteListPolicies.objects.filter(policy_id__in=id_list)
    else:
        # 선택된 게 없으면 기존 필터링(전체 목록) 사용
        queryset = get_generic_filtered_queryset(request, WhiteListPolicies, WHITELIST_SEARCH_FIELDS)
        
    queryset = queryset.select_related('creator', 'updator').order_by('policy_id')
    file_format = request.GET.get('format', 'csv')

    # 매핑 로직
    def whitelist_mapper(item):
        # 등록일 및 수정일 KST 변환
        local_created_at = timezone.localtime(item.created_at).strftime('%Y-%m-%d %H:%M') if item.created_at else '-'
        local_updated_at = timezone.localtime(item.updated_at).strftime('%Y-%m-%d %H:%M') if item.updated_at else '-'
        
        return [
            item.policy_id, 
            item.policy_name, 
            item.domain, 
            item.get_is_apply_display(), 
            item.creator.username if item.creator else '-',
            local_created_at, 
            item.updator.username if item.updator else '-',
            local_updated_at
        ]

    # 공통 내보내기 함수 호출 (최상단 import 사용)
    return export_to_response(
        queryset=queryset,
        user=request.user,
        file_format=file_format,
        filename="threatlens_whitelist",
        header_row=['정책ID', '정책이름', '허용도메인', '적용상태', '등록자', '등록일시', '수정자', '수정일시'],
        mapping_func=whitelist_mapper
    )
