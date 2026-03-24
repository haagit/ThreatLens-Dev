#pragma once
#include "engine_define.h"

#define FLAG_WHITE 1
#define FLAG_BLACK 2

// --------------- 메인에서 호출하는 함수 --------------- //
/**
 * @brief 정책 매니저를 초기화하고 초기 정책을 로드합니다.
 * @return int 성공 시 0, 실패 시 -1
 */
int init_policy_manager(void);

/**
 * @brief 정책 매니저를 종료하고 현재 정책 메모리를 해제합니다.
 */
void close_policy_manager(void);
// ====================================================== //

// --------------- 제공하는 함수 --------------- //
/**
 * @brief 새로운 정책을 DB로부터 읽어와 무중단으로 교체합니다.
 * @details 이전 정책을 사용 중인 스레드가 모두 종료(ref_cnt == 0)될 때까지 대기 후 메모리를 해제합니다.
 * @return int 성공 시 0, 실패 시 -1
 */
int update_policy(void);

/**
 * @brief 패킷 메타데이터를 기반으로 전체 정책(Hash, Regex)을 통합 검사합니다.
 * * @details 
 * 1. 엔진 상태 및 도메인 존재 여부 등 필수 인자를 사전 검증합니다.
 * 2. 원자적 연산(Atomic)과 참조 카운팅(Ref-count)을 통해 정책 교체 중에도 안전한 데이터 접근을 보장합니다.
 * 3. 효율적인 시간 검사를 위해 현재 시간을 1회 계산하여 하위 검사 함수들에 전달합니다.
 * 4. 우선순위 검사 수행:
 * - @b 단계 @b 1: 화이트리스트 해시 테이블 검사 (FLAG_WHITE)
 * - @b 단계 @b 2: 블랙리스트 해시 테이블 검사 (FLAG_BLACK)
 * - @b 단계 @b 3: 정규표현식 리스트 검사 (check_regex)
 * 5. 검사 완료 후 사용 중인 정책 데이터의 참조 카운트를 감소시키고 최종 결과를 반환합니다.
 * * @param p_meta    분석된 패킷 정보(도메인, IP 등)를 담고 있는 구조체 포인터
 * * @return POLICYRESULT 
 * - POLICY_SAFE / POLICY_BLOCK / POLICY_WARNING: 정책 매칭 결과
 * - POLICY_UNKNOWN: 매칭되는 정책이 없을 경우 (기본값)
 * - POLICY_END: 입력 인자 오류 또는 엔진 초기화 실패 시
 */
POLICYRESULT observe_policy(ParseMeta* p_meta);
// ============================================= //

// --------------- policy manager 내부 함수 --------------- //
/**
 * @brief 새로운 정책 데이터 객체를 생성하고 데이터를 로드합니다.
 * @details 메모리를 할당하고 ref_cnt를 0으로 초기화한 뒤, DB 등으로부터 
 * 화이트/블랙리스트 및 정규표현식, 타임존 데이터를 채워넣습니다.
 * @param out_data 생성된 PolicyData 구조체의 주소를 전달받을 이중 포인터
 * @return int 성공 시 0, 메모리 할당 실패 또는 로드 오류 시 -1 반환
 */
int get_policy(PolicyData** out_data);

int init_timezone(PolicyData* p_data, MYSQL* conn);

int init_whitelist(PolicyData* p_data, MYSQL* conn);

int init_blacklist_domain(PolicyData* p_data, MYSQL* conn);

int init_blacklist_regex(PolicyData* p_data, MYSQL* conn);

/**
 * @brief 현재 시간이 지정된 타임존 정책 범위 내에 있는지 확인합니다.
 * @param p_data 정책 데이터 포인터
 * @param index 타임존 리스트 인덱스
 * @param tm_info 미리 계산된 시간 구조체
 * @return int 범위 내 1, 범위 외 0, 에러 -1
 */
int is_in_timezone(PolicyData* p_data, int index, struct tm* tm_info);

/**
 * @brief 해시 테이블(화이트/블랙리스트)에서 도메인을 검색하고 최종 정책 액션을 결정합니다.
 * * @details 
 * 1. 입력받은 도메인 문자열의 해시 인덱스를 계산합니다.
 * 2. flag 값에 따라 화이트리스트 또는 블랙리스트 해시 테이블을 선택합니다.
 * 3. 해당 인덱스의 연결 리스트(Chaining)를 순회하며 문자열이 일치하는 노드를 찾습니다.
 * 4. 노드를 찾으면 현재 시간이 허용된 시간대(Timezone)인지 확인합니다.
 * 5. 시간 내라면 노드에 정의된 action을 반환하고, 시간 외라면 action을 반환(SAFE <-> BLOCK)합니다.
 * * @param p_data    현재 참조 중인 정책 데이터 구조체 포인터
 * @param str       검사 대상 도메인 문자열
 * @param tm_info   미리 계산된 현재 시간 정보 구조체 포인터
 * @param flag      검사할 테이블 구분 (FLAG_WHITE 또는 FLAG_BLACK)
 * * @return POLICYRESULT 
 * - POLICY_SAFE/BLOCK/WARNING: 매칭 성공 및 시간대 고려 최종 액션
 * - POLICY_UNKNOWN: 테이블 내에 도메인이 존재하지 않을 때
 * - POLICY_END: 인자 오류 또는 잘못된 flag 입력 시
 */
POLICYRESULT find_node(PolicyData* p_data, ParseMeta* p_meta, struct tm* tm_info, int flag);

/**
 * @brief 정규표현식 리스트를 순회하며 도메인 패턴 매칭 및 정책을 검사합니다.
 * * @details 
 * 1. p_data 내의 regex_list(연결 리스트)를 처음부터 끝까지 탐색합니다.
 * 2. regexec()를 통해 도메인 문자열이 컴파일된 정규식 패턴에 매칭되는지 확인합니다.
 * 3. 매칭될 경우, 해당 노드의 스케줄(Timezone)을 확인하여 최종 액션을 결정합니다.
 * 4. 스케줄 범위 밖일 경우, 정책의 액션을 반전(SAFE <-> BLOCK)시켜 반환합니다.
 * * @param p_data    현재 참조 중인 정책 데이터 구조체 포인터
 * @param str       검사 대상 도메인 문자열
 * @param tm_info   미리 계산된 현재 시간 정보 구조체 포인터 (성능 최적화용)
 * * @return POLICYRESULT 
 * - POLICY_SAFE/BLOCK/WARNING: 매칭 성공 및 정책 결정 시
 * - POLICY_UNKNOWN: 매칭되는 정규식 패턴이 없을 때
 * - POLICY_END: 인자 오류 발생 시
 */
POLICYRESULT check_regex(PolicyData* p_data, ParseMeta* p_meta, struct tm* tm_info);

int link_node(PolicyNode* p_node, PolicyNode* p_new_node);

int link_regex_node(RegexNode* r_node, RegexNode* r_new_node);

/**
 * @brief 단일 정책 노드와 연결된 모든 후속 노드들을 해제합니다.
 * @details Linked List 구조를 따라가며 모든 노드를 순회하며 메모리를 반환합니다.
 * 노드 내부의 동적 할당된 문자열(text)이 있다면 함께 해제합니다.
 * @param p_node 해제할 리스트의 시작 노드 포인터
 */
void free_policy_node(PolicyNode* p_node);

/**
 * @brief 정규표현식 연결 리스트의 모든 자원을 재귀적으로 해제합니다.
 * * @details 이 함수는 주어진 리스트의 시작 노드부터 끝까지 순회하며 다음 자원들을 해제합니다:
 * 1. 각 노드의 정규표현식 패턴 문자열 (pattern_str)
 * 2. POSIX regcomp를 통해 컴파일된 정규식 객체 (regex)
 * 3. RegexNode 구조체 자체 메모리
 * * @param regex_node 해제할 RegexNode 연결 리스트의 헤드 포인터. 
 * NULL이 입력될 경우 아무 작업도 수행하지 않고 복귀합니다.
 * * @note 이 함수를 호출한 후에는 전달된 노드 포인터를 다시 참조해서는 안 됩니다(Dangling Pointer 방지).
 */
void free_regex_node(RegexNode* regex_node);

/**
 * @brief PolicyData 구조체 전체와 내부의 모든 리스트/메모리를 해제합니다.
 * @details 화이트/블랙 도메인 해시 테이블, 타임존 리스트, 정규표현식 리스트를 
 * 순차적으로 순회하며 할당된 모든 메모리를 시스템에 반환합니다.
 * @param p_data 해제할 정책 데이터 구조체 포인터
 */
void free_policy(PolicyData* p_data);
// ======================================================== //