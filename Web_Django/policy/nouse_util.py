# 공통 유틸리티 함수
def get_next_seq_id(seq_name, prefix, zfill_num=10):
    from django.db import connection
    with connection.cursor() as cursor:
        # MariaDB에서 각 테이블용으로 미리 만들어둔 시퀀스 이름을 사용함
        cursor.execute(f"SELECT NEXT VALUE FOR {seq_name}")
        next_val = cursor.fetchone()[0]
        return f"{prefix}_{str(next_val).zfill(zfill_num)}"