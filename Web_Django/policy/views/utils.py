import csv, os
from django.db import transaction
from django.http import HttpResponse
from datetime import datetime
import logging

logger = logging.getLogger(__name__)

def signal_policy_update():
    """
    C 엔진(ThreatLens)에게 정책 업데이트를 알리는 플래그 파일을 생성
    트랜잭션이 진행 중이라면 커밋 후 실행되고, 아니면 즉시 실행
    """
    reload_path = "/tmp/threatlens.reload"
    def create_flag_file():
        try:
            # 'a' 모드는 파일이 없으면 생성하고, 있으면 수정 시간만 업데이트
            with open(reload_path, 'a'):
                os.utime(reload_path, None)
                os.chmod(reload_path, 0o666)
        except Exception as e:
            pass
    # 현재 db 트랜잭션 걸려 있다면 커밋 완료 후 실행, 없으면 즉시 실행
    transaction.on_commit(create_flag_file)
    print("--- Reload File Created ---")
    
def get_visual_length(text):
    """한글은 2칸, 영문/숫자는 1칸으로 계산하는 함수"""
    length = 0
    for char in str(text):
        if ord('가') <= ord(char) <= ord('힣'): # 한글 범위
            length += 2
        else:
            length += 1
    return length

def export_to_response(queryset, user, file_format, filename, header_row, mapping_func):
    """
    queryset: 필터링된 데이터들
    user: request.user (로그용)
    file_format: 'csv' 또는 'txt'
    filename: 다운로드될 파일명 (확장자 제외)
    header_row: CSV 첫 줄에 들어갈 리스트
    mapping_func: 각 row(item)를 리스트 형식으로 변환해주는 함수
    """
    if file_format == 'txt':
        response = HttpResponse(content_type='text/plain; charset=utf-8')
        response['Content-Disposition'] = f'attachment; filename="{filename}.txt"'
        
        all_rows = [header_row]
        for item in queryset:
            all_rows.append([str(x) if x is not None else '-' for x in mapping_func(item)])
        
        # 시각적 너비 기준으로 최대 길이 계산
        col_widths = []
        for i in range(len(header_row)):
            max_w = max(get_visual_length(row[i]) for row in all_rows)
            col_widths.append(max_w + 2) # 여유 공간 2칸
        
        lines = [
            f"=== ThreatLens Report: {filename} ===\n",
            f"Exported by: {user}\n",
            f"Exported at: {datetime.now().strftime('%Y-%m-%d %H:%M:%S')}\n",
            "=" * (sum(col_widths) + len(header_row) * 2) + "\n"
        ]
        
        for i, row in enumerate(all_rows):
            formatted_row = ""
            for j, cell in enumerate(row):
                text = str(cell)
                # 시각적 너비에 맞춰 공백 채우기
                padding = col_widths[j] - get_visual_length(text)
                formatted_row += text + (" " * padding)
                if j < len(row) - 1:
                    formatted_row += "| "
            lines.append(formatted_row.rstrip() + "\n")
            
            if i == 0:
                lines.append("-" * (sum(col_widths) + len(header_row) * 2) + "\n")
        
        response.write("".join(lines).encode('utf-8'))
        return response
        
    else:  # 기본값은 CSV
        response = HttpResponse(content_type='text/csv')
        response['Content-Disposition'] = f'attachment; filename="{filename}.csv"'
        response.write(u'\ufeff'.encode('utf8'))  # 엑셀 한글 깨짐 방지
        
        writer = csv.writer(response)
        writer.writerow(header_row)
        for item in queryset:
            writer.writerow(mapping_func(item))
            
        return response


def get_generic_filtered_queryset(request, model_class, search_fields):
    """
    search_fields: {'policy_id': 'id', 'policy_name': 'name', 'domain': 'target'}
    위와 같이 쿼리스트링 파라미터명과 DB 컬럼명을 매핑해서 넘겨받음
    """
    queryset = model_class.objects.select_related('creator', 'updator').all().order_by('-created_at')
    
    # 1. 체크박스 선택 항목 우선 처리 (export 등에서 사용)
    selected_ids_str = request.GET.get('selected_ids', '').strip()
    if selected_ids_str:
        id_list = [i.strip() for i in selected_ids_str.split(',') if i.strip()]
        # id 컬럼명은 보통 고정이거나 매핑 가능
        id_col = search_fields.get('policy_id', 'policy_id')
        return queryset.filter(**{f"{id_col}__in": id_list})

    # 2. 동적 필터링
    filters = {}
    for param_name, db_col in search_fields.items():
        val = request.GET.get(param_name, '').strip()
        
        # 값이 없거나, 'all', 'None' 문자열은 무시
        if not val or val.lower() in ['all', 'none']:
            continue
            
        # 숫자형 필드나 날짜 필드는 icontains를 사용하지 않음
        # policy_id, danger_level 등은 완전 일치(=) 필터링
        if any(key in param_name for key in ['id', 'is_apply', 'creator', 'level', 'source']):
            filters[db_col] = val
        else:
            # 문자열 필드만 부분 일치 적용
            filters[f"{db_col}__icontains"] = val

    # 삭제된 항목 제외 (공통 정책) (is_apply 필드가 있는 모델만)
    field_names = [f.name for f in model_class._meta.get_fields()]
    if 'is_apply' in field_names:
        # 검색 조건에서 상태를 직접 지정하지 않은 경우에만 삭제 항목(-1) 제외
        is_apply_val = request.GET.get('is_apply', 'all')
        if is_apply_val == 'all':
            queryset = queryset.exclude(is_apply=-1) # STATUS.DELETED

    return queryset.filter(**filters)

# 공통 유틸리티 함수
def get_next_seq_id(seq_name, prefix, zfill_num=10):
    from django.db import connection
    with connection.cursor() as cursor:
        # MariaDB에서 각 테이블용으로 미리 만들어둔 시퀀스 이름을 사용함
        cursor.execute(f"SELECT NEXT VALUE FOR {seq_name}")
        next_val = cursor.fetchone()[0]
        return f"{prefix}_{str(next_val).zfill(zfill_num)}"