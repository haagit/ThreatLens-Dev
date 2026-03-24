from django.shortcuts import render, redirect
from django.core.paginator import Paginator
from django.contrib.auth.decorators import login_required
from django.db import transaction
from django.contrib import messages
from django.utils import timezone
from django.utils.timezone import is_aware, make_aware
import logging
from django.http import JsonResponse
from django.contrib.auth.models import User
from ..models import BlackListPolicies, AuthUser, AccessTimePolicies, WhiteListPolicies
from .utils import export_to_response, get_generic_filtered_queryset
from django.db.models import Q
from django.utils.dateparse import parse_date # 등록일 범위 필터링용
from datetime import datetime, time #등록일 범위 필터링용
from django.contrib.admin.models import LogEntry, ADDITION, CHANGE, DELETION
from django.contrib.contenttypes.models import ContentType
from .utils import signal_policy_update

logger = logging.getLogger(__name__)
STATUS = BlackListPolicies.Status

BLACKLIST_SEARCH_FIELDS = {
    'policy_id': 'policy_id',
    'policy_name': 'policy_name',
    # 'domain': 'domain',
    # 'regex_pattern': 'regex_pattern__icontains', # 수동 처리 할 것
    'is_apply': 'is_apply',
    # 'is_temporary': 'is_temporary', # 0 : 영구 1: 임시
    'danger_level': 'danger_level', 
    'category': 'category__icontains',
    'description': 'description',
    'creator': 'creator__username',
    'updator': 'updator__username',
    'time_zone': 'time_zone__time_zone_name__icontains',
}

@login_required
def check_blacklist_domain_duplicate(request):
    """
    블랙리스트 도메인 중복 여부 체크 API
    """
    domain = request.GET.get('domain', '').strip()
    # 수정 모드일 때 본인 ID를 제외하기 위해 'policy_id'를 받음
    p_id = request.GET.get('policy_id', '').strip() 
    
    if not domain:
        return JsonResponse({'is_duplicate': False})

    # 삭제되지 않은(-1) 정책 중 중복 확인
    query = BlackListPolicies.objects.filter(domain=domain).exclude(is_apply=STATUS.DELETED)
    # 수정 모드인 경우, 현재 수정 중인 정책 ID는 중복 검사에서 제외
    if p_id:
        query = query.exclude(policy_id=p_id)
    
    exists = query.exists()    
    return JsonResponse({'is_duplicate': exists})

@login_required
@transaction.atomic
def blacklist_view(request):
    """
    블랙리스트 정책 관리 메인 뷰
    """
    # 1. POST 요청 처리 (등록/수정/삭제/복구)
    if request.method == "POST":
        
        content_type = ContentType.objects.get_for_model(BlackListPolicies)
        
        # 원본 데이터 수집
        action_mode = request.POST.get('action_mode')
        p_id = request.POST.get('policy_id')
        p_name = request.POST.get('policy_name', '').strip()
        p_domain = request.POST.get('domain', '').strip()
        p_regex = request.POST.get('regex_pattern', '').strip()
        p_category = request.POST.get('category', '기타')
        p_memo = request.POST.get('description', '').strip()
        p_time_zone_id = request.POST.get('time_zone') # 타임존 ID
        p_source = request.POST.get('created_source','1')
        
        raw_expired_at = request.POST.get('expired_at', '').strip()
        p_expired_at = raw_expired_at if raw_expired_at else None

        p_is_temp = 1 if request.POST.get('is_temporary') == '1' else 0
        
        # 타입 변환 및 필수 객체 조회
        try:  
            p_danger = int(request.POST.get('danger_level', 2)) # 차단이 기본 정책
            p_is_apply = int(request.POST.get('is_apply', STATUS.ACTIVE))
            
            # is_temporary: 체크박스/스위치 1(임시), 0(영구)
            # raw_is_temp = request.POST.get('is_temporary')
            # p_is_temp = int(raw_is_temp) if raw_is_temp is not None else None
            
            # 타임존 인스턴스 조회 ( 없는 경우 DoesNotExist )
            time_zone_inst = None
            if p_time_zone_id:
                time_zone_inst = AccessTimePolicies.objects.get(time_zone_id=p_time_zone_id)            
            
        except (ValueError, TypeError, AccessTimePolicies.DoesNotExist):
            p_danger, p_is_apply, p_is_temp, time_zone_inst = 2, STATUS.ACTIVE, 0, None
        
        # 비즈니스 로직 실행
        try:
            # --- 삭제/복구 로직 ---
            if action_mode in ['delete', 'restore']:
                policy = BlackListPolicies.objects.get(policy_id=p_id)
                if action_mode == 'delete':
                    if policy.is_apply == STATUS.DELETED:
                        obj_repr = policy.policy_name
                        policy.delete()
                        LogEntry.objects.log_action(
                            user_id=request.user.id,
                            content_type_id=content_type.pk,
                            object_id=p_id,
                            object_repr=obj_repr,
                            action_flag=DELETION,
                            change_message="데이터베이스에서 영구 삭제됨"
                        )
                        messages.success(request, f"블랙리스트 {p_id}가 영구 삭제되었습니다.")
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
                        messages.success(request, f"블랙리스트 {p_id}가 삭제 대기 상태로 변경되었습니다.")
                elif action_mode == 'restore':
                    policy.is_apply = STATUS.ACTIVE
                    policy.updator_id = request.user.id
                    policy.save()
                    messages.success(request, f"블랙리스트 {p_id} 정책이 정상 복구되었습니다.")
                
            # --- 수정(Edit)/등록 로직 ---
            elif action_mode in ['add', 'edit'] or not action_mode:
                # 중복 검사 쿼리 최적화
                base_query = BlackListPolicies.objects.exclude(is_apply=STATUS.DELETED)
                if action_mode == 'edit' and p_id:
                    base_query = base_query.exclude(policy_id=p_id)

                domain_dup = base_query.filter(domain=p_domain).exists() if p_domain else False
                name_dup = base_query.filter(policy_name=p_name).exists()
                
                if domain_dup:
                    messages.error(request, f"⚠️ 도메인 '{p_domain}'이(가) 이미 사용 중입니다.")
                elif name_dup:
                    messages.error(request, f"⚠️ 정책 이름 '{p_name}'이(가) 이미 존재합니다.")
                else:
                    # 임시 정책 여부에 따른 만료일 최종 확정
                    final_expiry = p_expired_at if p_is_temp == 1 else None
                    if action_mode == 'edit' and p_id:                    
                        policy = BlackListPolicies.objects.get(policy_id=p_id)
                        # p_is_temp는 상단에서 0 또는 1로 전처리되어야 합니다.
                        policy.is_temporary = p_is_temp
                        policy.expired_at = final_expiry  # final_expiry = p_expired_at if p_is_temp == 1 else None
                        
        
                        # 중복 할당 제거 및 나머지 필드 일괄 업데이트
                        policy.policy_name = p_name
                        policy.domain = p_domain if p_domain else None
                        policy.regex_pattern = p_regex if p_regex else None
                        policy.category = p_category
                        policy.danger_level = p_danger
                        policy.is_apply = p_is_apply
                        policy.created_source = int(p_source)
                        policy.time_zone = time_zone_inst
                        policy.updator_id = request.user.id
                        policy.description = p_memo
                        
                        # 저장 실행 (여기서 최종 1회만 save)
                        policy.save()
                        LogEntry.objects.log_action(
                            user_id=request.user.id,
                            content_type_id=content_type.pk,
                            object_id=policy.pk,
                            object_repr=policy.policy_name,
                            action_flag=CHANGE,
                            change_message=f"블랙리스트 수정 (위험도: {p_danger}, 소스: {p_source})"                        
                        )                     
                        messages.success(request, "정책이 수정 되었습니다")
                        
                    else:
                        linked_old_id = request.POST.get('linked_old_policy_id')
        
                        if linked_old_id:
                            try:
                                # 해당 ID의 화이트리스트 정책 조회
                                old_policy = WhiteListPolicies.objects.get(policy_id=linked_old_id)
                                
                                # 상태 변경
                                if hasattr(old_policy, 'is_apply'):
                                    old_policy.is_apply = STATUS.DELETED
                                
                                # 2. 업데이트 정보 기록
                                old_policy.updator_id = request.user.id
                                new_memo = f"\n[전환] {request.user.username}에 의해 블랙리스트로 전환됨 (삭제 대기)"
                                old_policy.description = (old_policy.description or "") + new_memo
                                
                                old_policy.save()

                            except WhiteListPolicies.DoesNotExist:
                                logger.warning(f"[POLICY_LINK_ERROR] WhiteList ID {linked_old_id} 찾을 수 없음")
                                pass
                            
                        # 등록 모드일 때는 값이 없으면 0(영구)을 기본값으로 사용
                        final_is_temp = p_is_temp if p_is_temp is not None else 0
                        
                        new_blacklist = BlackListPolicies.objects.create(
                        policy_name=p_name, 
                        domain=p_domain if p_domain else None,
                        regex_pattern=p_regex if p_regex else None,
                        category=p_category,
                        danger_level=p_danger,
                        is_temporary=final_is_temp,
                        expired_at=final_expiry,
                        is_apply=p_is_apply,
                        created_source=int(p_source),
                        creator_id=request.user.id,
                        updator_id=request.user.id,
                        description=p_memo,
                        time_zone=time_zone_inst,
                        )
                        LogEntry.objects.log_action(
                            user_id=request.user.id,
                            content_type_id=content_type.pk,
                            object_id=new_blacklist.pk,
                            object_repr=new_blacklist.policy_name,
                            action_flag=ADDITION,
                            change_message="탐지 로그 기반 또는 수동 블랙리스트 등록"
                        )
                        messages.success(request, "새로운 블랙리스트 정책이 등록되었습니다.")
            
            # 모든 처리가 성공적으로 끝난 직후 (트랜잭션 커밋 예약)
            if action_mode in ['add', 'edit', 'delete', 'restore']:
                signal_policy_update()
                
        except BlackListPolicies.DoesNotExist:
            messages.error(request, "존재하지 않는 정책입니다.")
            logger.error(f"[BLACKLIST_ERROR] ID {p_id} not found")
        except Exception as e:
            messages.error(request, f"오류 발생: {str(e)}")
            logger.error(f"[BLACKLIST_ERROR] {str(e)}")
            
        
        # AJAX 요청 여부 확인
        is_ajax = request.headers.get('X-Requested-With') == 'XMLHttpRequest' or \
                  'application/json' in request.headers.get('Accept', '')

        # 메시지 저장소에서 마지막 메시지 추출
        storage = messages.get_messages(request)
        last_msg = ""
        is_success = True
        for message in storage:
            last_msg = message.message
            if message.level == messages.ERROR:
                is_success = False

        if is_ajax:
            return JsonResponse({
                'status': 'success' if is_success else 'error',
                'message': last_msg,
                'log_id': request.POST.get('log_id') # 로그 모니터링에서 보낸 log_id
            }, status=200 if is_success else 400)

        # 일반적인 관리 페이지에서의 요청은 기존처럼 리다이렉트
        return redirect('policy:blacklist')

    # 2. GET 요청 처리 (조회)
    query_params = request.GET.copy()
    date_range = query_params.pop('date_range', [None])[0]
    expire_range = query_params.pop('expire_range', [None])[0]
    # generic 함수가 is_temporary를 멋대로 필터링하지 않도록 파라미터에서 미리 꺼냄
    is_temp_search = query_params.pop('is_temporary', [None])[0]
    
    # generic 함수 호출 (BLACKLIST_SEARCH_FIELDS에서 'is_temporary'는 유지해도 무방하나 아래 로직이 우선함)
    queryset = get_generic_filtered_queryset(request, BlackListPolicies, BLACKLIST_SEARCH_FIELDS)
    
    # 관계모델 성능 최적화(JOIN)
    queryset = queryset.select_related('creator', 'updator', 'time_zone').order_by('-policy_id')
    
    # 도메인/패턴 통합 검색 처리
    domain_pattern = request.GET.get('domain_pattern', '').strip()
    if domain_pattern:
        
        queryset = queryset.filter(
            Q(domain__icontains=domain_pattern) | 
            Q(regex_pattern__icontains=domain_pattern)
        )
    
    all_users = User.objects.filter(is_active=True).values_list('username', flat=True).order_by('username')
    # 모델명(AccessTimePolicies)에 맞춰 변수명 통일
    time_zone_list = AccessTimePolicies.objects.all().order_by('time_zone_name')
    
    # 등록일 범위 필터 (created_at 기준) (문자열 연산 방지를 위해 parse_date 사용)
    
    if date_range:
        date_range = date_range.strip()
        try:
            if ' - ' in date_range:
                dates = [d.strip() for d in date_range.split(' - ')]
                if len(dates) == 2:
                    start_date = parse_date(dates[0])
                    end_date = parse_date(dates[1])
                    if start_date and end_date:
                        # date 객체로 필터링해야 SQL에 따옴표(' ')가 정상적으로 붙습니다.
                        # __date 대신 range와 datetime 객체를 써서 따옴표를 강제합니다.
                        start_dt = datetime.combine(start_date, time.min)
                        end_dt = datetime.combine(end_date, time.max)
                        queryset = queryset.filter(created_at__range=(start_dt, end_dt))
            else:
                # ' - '가 없는 경우 즉, 단일 날짜인 경우
                dt = parse_date(date_range)
                if dt:
                    # 단일 날짜도 시간을 포함한 범위로 처리하는게 가장 안전합니다.
                    start_dt = datetime.combine(dt, time.min)
                    end_dt = datetime.combine(dt, time.max)
                    queryset = queryset.filter(created_at__range=(start_dt, end_dt))            
        except (ValueError, TypeError):
            pass
        
    # 만료일 범위 필터 (expiry_range)
    # 스위치가 켜져 있을 때(is_temporary=1)를 기준으로 날짜 필터 적용
    is_temp_search = request.GET.get('is_temporary') # 스위치 name 값 일치
    expire_range = request.GET.get('expire_range')
    if is_temp_search == '1':
        # 임시 정책만 필터링 (is_temporary=1)
        queryset = queryset.filter(is_temporary=1)
        # 임시 정책일 때만 만료일 날짜 필터가 의미가 있음
        if expire_range and expire_range != 'None' and expire_range.strip() != '':
            try:
                if ' - ' in expire_range:
                    ex_dates = [d.strip() for d in expire_range.split(' - ')]
                    ex_start = parse_date(ex_dates[0])
                    ex_end = parse_date(ex_dates[1])
                    if ex_start and ex_end:
                        queryset = queryset.filter(expired_at__date__range=[ex_start, ex_end])
                else:
                    ex_dt = parse_date(expire_range.strip())
                    if ex_dt:
                        queryset = queryset.filter(expired_at__date=ex_dt)
            except (ValueError, TypeError):
                pass
    elif is_temp_search == '0':
        queryset = queryset.filter(is_temporary=0)
    else:
        pass # 아무 필터도 안걸어서 전체목록이 나오게 함
        
                    
    # AI 탐지 정책 필터 (created_source)
    is_ai_search = request.GET.get('created_source')   # AI 탐지 스위치 (value="2")
    if is_ai_search == '2':
        queryset = queryset.filter(created_source=2)
        
    # print(queryset.query)
    
    # 페이징
    paginator = Paginator(queryset, 10)
    page_obj = paginator.get_page(request.GET.get('page'))

    # 템플릿 전달
    context = {
        'page_obj': page_obj,
        'STATUS': STATUS,
        'all_users': list(all_users),
        'time_zones': time_zone_list, # 템플릿의 select box에서 사용
        # 일반 검색 필드
        'search_policy_id': request.GET.get('policy_id', ''),
        'search_policy_name': request.GET.get('policy_name', ''),
        'search_category': request.GET.get('category',''),
        'search_domain': request.GET.get('domain', ''),
        'search_is_apply': request.GET.get('is_apply', 'all'),
        'search_danger_level': request.GET.get('danger_level', 'all'),
        'search_creator': request.GET.get('creator', 'all'),
        'search_description': request.GET.get('description', ''),
        'search_time_zone': request.GET.get('time_zone', ''),
        'search_domain_pattern': domain_pattern, # 템플릿의 input value로 사용
        # 날짜 범위
        'search_date_range': date_range,
        'search_expire_range': expire_range, # 화면의 value="{{ search_expire_range }}"와 매칭
        #스위치 상태
        'search_is_temporary': is_temp_search, # '1' 이면 스위치 ON 유지
        'search_created_source': is_ai_search,   # '2' 이면 AI 스위치 ON 유지
    }
    return render(request, 'policy/blacklist.html', context)




@login_required
def blacklist_export(request):
    """
    블랙리스트 모든 데이터 내보내기 (CSV/Excel)
    """
    # 0. 체크박스 선택 여부 확인
    selected_ids = request.GET.get('selected_ids')
    
    if selected_ids:
        # 선택된 ID가 있으면 해당 ID들만 필터링
        id_list = [id.strip() for id in selected_ids.split(',') if id.strip()]
        queryset = BlackListPolicies.objects.filter(policy_id__in=id_list)
    else:
        # 선택된 게 없으면 기존 필터링(전체 목록) 사용
        queryset = get_generic_filtered_queryset(request, BlackListPolicies, BLACKLIST_SEARCH_FIELDS)
    
    # 1. 쿼리셋 최적화 (모든 관계 모델 포함)
    queryset = queryset.select_related('creator', 'updator', 'time_zone').order_by('policy_id')
    
    file_format = request.GET.get('format', 'csv')
    

    # 안전하게 로컬 시간을 반환하는 유틸리티 함수
    def get_safe_localtime(dt):
        if not dt:
            return '-'
        try:
            # 시간대 정보가 없으면(Naive) 현재 설정된 시간대를 주입(Aware)
            if not is_aware(dt):
                dt = make_aware(dt)
            return timezone.localtime(dt).strftime('%Y-%m-%d %H:%M')
        except Exception:
            return str(dt)
        
        

    def blacklist_mapper(item):
        local_created_at = get_safe_localtime(item.created_at)
        local_updated_at = get_safe_localtime(item.updated_at)
        # 위험도 표시 변환 (예: 1->경고, 2->차단)
        danger_text = "차단" if item.danger_level == 2 else "경고"
        
        # 만료일 처리 (데이터가 있을 때만 localtime 변환 후 포맷팅)
        expiry_text = get_safe_localtime(item.expired_at) if item.expired_at else "-"

            
        # 2. 텍스트 변환 로직 (기존과 동일)
        danger_text = "차단" if item.danger_level == 2 else "경고"
        apply_status = item.get_is_apply_display()
        temp_text = "임시" if item.is_temporary == 1 else "영구"
        source_text = "관리자" if item.created_source == 1 else "AI탐지"
        tz_name = item.time_zone.time_zone_name if item.time_zone else "24시간 상시"

        # [모든 컬럼 매핑]
        return [
            item.policy_id,         # 정책 ID
            item.policy_name,       # 정책 이름
            item.domain or '-',     # 도메인
            item.regex_pattern or '-', # 정규식 패턴
            item.category,          # 카테고리
            danger_text,            # 위험도(차단/경고)
            temp_text,              # 정책 유형(영구/임시)
            expiry_text,            # 만료 일시
            tz_name,                # 적용 시간대
            apply_status,           # 현재 상태(적용/미적용/삭제)
            source_text,            # 등록 소스(관리자/AI)
            item.creator.username if item.creator else '-', # 등록자
            # item.created_at.strftime('%Y-%m-%d %H:%M'),    # 등록일
            local_created_at,       # kst적용
            item.updator.username if item.updator else '-', # 최종 수정자
            local_updated_at,         # 수정일시 (KST 적용됨)
            item.description or '-' # 상세 메모
        ]
    # 공통 내보내기 함수 호출 (최상단 import 사용)
    return export_to_response(
        queryset=queryset,
        user=request.user,
        file_format=file_format,
        filename="threatlens_blacklist",
        header_row=[
            '정책ID', '정책이름', '도메인', '정규식패턴', '카테고리', 
            '위험도', '정책유형', '만료일시', '적용시간대', '상태', 
            '등록출처', '등록자', '등록일시', '수정자', '수정일시', '상세설명'
        ],
        mapping_func=blacklist_mapper
    )