from django.shortcuts import render, redirect
from django.db import transaction
from django.contrib import messages
from django.contrib.auth.decorators import login_required
from datetime import datetime

# 모델 및 유틸리티 임포트
from ..models import AccessTimePolicies, AuthUser
from .utils import export_to_response, get_generic_filtered_queryset, get_next_seq_id

# 필터링 매핑 (DB 컬럼 기준)
TIMEZONELIST_SEARCH_FIELDS = {
    'time_zone_id': 'time_zone_id',
    'time_zone_name': 'time_zone_name',
    'description': 'description',
}

@login_required
@transaction.atomic
def time_list_view(request):
    if request.method == "POST":
        action_mode = request.POST.get('action_mode')
        tz_id = request.POST.get('time_zone_id')
        tz_name = request.POST.get('time_zone_name')
        start_t = request.POST.get('start_time')
        end_t = request.POST.get('end_time')
        # 요일 비트마스크 합계
        days = sum(map(int, request.POST.getlist('days_of_week')))
        memo = request.POST.get('description')

        try:
            if action_mode == 'add':
                # 신규 등록 시 ID 생성 (prefix 'TZ' 예시)
                new_id = get_next_seq_id('SEQ_ACCESS_TIME', 'TZ', 6)
                
                AccessTimePolicies.objects.create(
                    time_zone_id=new_id,
                    time_zone_name=tz_name,
                    utc=9,  # 고정값 또는 필요시 폼에서 받음
                    start_time=start_t,
                    end_time=end_t,
                    days_of_week=days,
                    creator_id=request.user.id,
                    updator_id=request.user.id,
                    description=memo
                )
                messages.success(request, f"새 정책[{new_id}]이 등록되었습니다.")

            elif action_mode == 'edit' and tz_id:
                policy = AccessTimePolicies.objects.get(time_zone_id=tz_id)
                policy.time_zone_name = tz_name
                policy.start_time = start_t
                policy.end_time = end_t
                policy.days_of_week = days
                policy.updator_id = request.user.id
                policy.description = memo
                policy.save()
                messages.success(request, f"정책[{tz_id}]이 수정되었습니다.")
            
        except Exception as e:
            messages.error(request, f"저장 중 오류 발생: {str(e)}")

        return redirect('policy:access_time_list')

    # GET 요청: 모든 필드를 조회하기 위해 select_related 사용
    queryset = get_generic_filtered_queryset(request, AccessTimePolicies, TIMEZONELIST_SEARCH_FIELDS)
    
    # 모델의 모든 관계(creator, updator)를 포함하여 조회
    time_zones = queryset.select_related('creator', 'updator').order_by('-created_at')

    context = {
        'time_zones': time_zones,
        # 검색 값 유지용
        'search_id': request.GET.get('time_zone_id', ''),
        'search_name': request.GET.get('time_zone_name', ''),
    }
    return render(request, 'policy/access_time.html', context)


@login_required
def time_export(request):
    """
    모든 필드를 포함하여 TXT/CSV 내보내기
    """
    queryset = get_generic_filtered_queryset(request, AccessTimePolicies, TIMEZONELIST_SEARCH_FIELDS)
    queryset = queryset.select_related('creator', 'updator')
    
    filename = f"AccessTimePolicies_{datetime.now().strftime('%Y%m%d')}"
    
    # 모델 필드 전부에 대응하는 헤더
    header_row = [
        'ID', '정책명', 'UTC', '시작시간', '종료시간', 
        '요일비트', '등록자', '등록일시', '수정자', '수정일시', '설명'
    ]
    
    def mapping_func(item):
        return [
            item.time_zone_id,
            item.time_zone_name,
            item.utc,
            item.start_time.strftime('%H:%M') if item.start_time else '-',
            item.end_time.strftime('%H:%M') if item.end_time else '-',
            item.days_of_week,
            item.creator.username if item.creator else '-',
            item.created_at.strftime('%Y-%m-%d %H:%M') if item.created_at else '-',
            item.updator.username if item.updator else '-',
            item.updated_at.strftime('%Y-%m-%d %H:%M') if item.updated_at else '-',
            item.description or ''
        ]
    
    file_format = request.GET.get('format', 'csv').lower()
    
    return export_to_response(
        queryset=queryset,
        user=request.user.username,
        file_format=file_format,
        filename=filename,
        header_row=header_row,
        mapping_func=mapping_func
    )