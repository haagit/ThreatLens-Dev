
#pragma once

// #ifndef DB_FUNCTION_H
// #define DB_FUNCTION_H

#include "db_connector.h"   // ConnectionPool, MYSQL, PacketLog 타입 사용

// 옵션 비트필드: 옵션 확장을 위해 사용
// #define QUERY_FLAG_SKIP_VALIDATION 0x01  // 컬럼 값 검증(validation) 스킵

// 컬럼 매핑 구조체
typedef struct {
    const char *column_name;              // DB 컬럼명
    enum enum_field_types mysql_type;     // MySQL 타입
    size_t offset;                        // 구조체 내 필드 오프셋
    bool (*validate)(const void *value);  // 검증 함수 포인터
    bool is_pointer;                      // 구조체에서 값이 포인터인지 (char*) 여부
    bool is_unsigned;                     // UNSIGNED 여부 (숫자형 타입용)
} ColumnMapping;

// 테이블 스키마 구조체
typedef struct {
    const char *table_name;             // 테이블 이름
    size_t column_count;                // 매핑된 컬럼 개수
    ColumnMapping *columns;             // 컬럼 매핑 배열
    size_t struct_size;                 // 관련 구조체의 sizeof 값
} TableSchema;

// 행 처리 모드
enum {
    FETCH_MODE_ARRAY = 0,   // 결과를 배열에 채우기 (기본)
    FETCH_MODE_CALLBACK     // 콜백을 통해 스트리밍 처리
};

/**
 * @brief 범용 쿼리 옵션 구조체
 * 
 * SELECT뿐 아니라 UPDATE/DELETE에서도 사용할 수 있도록 설계함
 * - max_rows, offset, order_by 등은 SELECT에만 의미가 있으나 구조체를 통일하면
 *   호출부가 일관된 인터페이스를 갖는다.
 * - 커스텀 플래그, 타임아웃 등은 모든 쿼리에서 활용 가능
 */
typedef struct {
    int max_rows;           // 결과 최대 개수 (0 또는 음수=제한 없음)
    int offset;             // 결과 오프셋
    char **where_cols;      // NULL로 종료되는 WHERE 절 컬럼명 배열
    const char *order_by;   // ORDER BY 절 문자열 (NULL이면 무시)
    int timeout_ms;         // 쿼리 시간 제한 (밀리초, 0=기본)
    int fetch_mode;         // 행 처리 모드 (FETCH_MODE_*)
    void (*row_callback)(void *ctx, void *row); // 스트리밍 콜백
    void *ctx;              // 콜백용 사용자 컨텍스트
    unsigned flags;         // 추가 옵션 비트필드
} QueryOptions;

/**
 * @brief 페이징을 위해 n번째 페이지를 가져오기 위한 QueryOptions 초기화
 * 
 * @param opts        QueryOptions 구조체 포인터
 * @param page_number 가져올 페이지 번호 (1부터 시작)
 * @param page_size   한 페이지에 보여줄 행 개수
 */
void init_paging_options(QueryOptions *opts, int page_number, int page_size);

/**
 * @brief 전체 페이지 수 계산
 * 
 * @param conn       MySQL 연결 핸들
 * @param table_name 테이블 이름
 * @param page_size  한 페이지 크기
 * @return 전체 페이지 수 (0이면 데이터 없음)
 */
int get_total_pages(MYSQL *conn, const char *table_name, int page_size);

/**
 * @brief 테이블 스키마에서 컬럼명에 해당하는 매핑 정보를 검색하는 함수
 * 
 * @param schema 테이블 스키마 정보
 * @param col_name 검색할 컬럼명
 * @return 해당 컬럼명에 대한 매핑 정보 포인터 (없으면 NULL)
 * - 매핑 정보에는 MySQL 타입, 구조체 내 필드 오프셋, 검증 함수 포인터 등이 포함됩니다.
 * - 이 함수는 insert_logs_dynamic()에서 컬럼명과 구조체 필드를 연결하는 데 사용됩니다.
 * - 예: "src_ip" 컬럼명으로 검색하면 ParseMeta 구조체의 src_ip 필드에 대한 매핑 정보를 반환합니다.
 * - 매핑 정보는 insert_logs_dynamic()에서 Prepared Statement 바인딩 시 활용됩니다.
 * - 매핑 정보가 없는 컬럼명은 insert_logs_dynamic()에서 오류로 처리되어 삽입이 실패합니다.
 * - 매핑 정보는 테이블 스키마 정의 시 ColumnMapping 배열로 설정되어야 합니다.
 * 
 * - 매핑 정보에는 검증 함수 포인터가 포함될 수 있으며, 값이 유효한지 검사하는 데 사용됩니다.
 * - 매핑 정보는 구조체 필드의 오프셋을 포함하므로, insert_logs_dynamic()에서 구조체 포인터와 오프셋을 이용해 필드 값을 동적으로 참조할 수 있습니다.
 * - 매핑 정보는 MySQL 타입을 포함하므로, insert_logs_dynamic()에서 적절한 MYSQL_BIND 설정에 활용됩니다.
 * - 매핑 정보는 컬럼명과 구조체 필드를 연결하는 핵심 역할을 하며, 동적 쿼리 실행의 유연성을 제공합니다.
 */
ColumnMapping *find_column_mapping(TableSchema *schema, const char *col_name);

/**
 * @brief 구조체 데이터를 기반으로 동적으로 INSERT 쿼리를 실행하는 함수
 * 
 * @param conn MySQL 연결 객체
 * @param query 사용자가 전달한 INSERT 쿼리 문자열 (예: "INSERT INTO packet_detection_logs (src_ip, dst_ip, ...) VALUES (?, ?, ...)")
 * @param struct_ptr 해당 테이블에 대응하는 구조체 포인터 (예: PacketLog *)
 * @param schema 테이블 메타정보 (컬럼명, 타입, 검증 함수 포인터 등)
 * @return true 성공, false 실패
 */
bool insert_table_dynamic(MYSQL *conn, const char *query, void *struct_ptr, TableSchema *schema);

bool update_table_dynamic(MYSQL *conn, const char *query, void *struct_ptr, TableSchema *schema,
                          QueryOptions *opts);

int select_table_dynamic(MYSQL *conn,
                         const char *query,
                         TableSchema *schema,
                         void *struct_ptr,       // WHERE 조건 값이 들어있는 구조체
                         void **results_out,     // 결과를 담을 구조체 포인터의 주소
                         QueryOptions *opts,
                         MYSQL_FIELD **fields_out,
                         int *col_count_out);

bool delete_table_dynamic(MYSQL *conn, const char *query, void *struct_ptr, TableSchema *schema,
                          QueryOptions *opts);

// #endif // DB_FUNCTION_H
