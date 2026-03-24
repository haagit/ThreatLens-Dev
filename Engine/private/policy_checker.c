/**
 * @file policy_checker.c
 * @brief 
 * - policy_manager모듈에 정책질의 전 도메인 정규화 후 전송
 * - 질의 답변에 따른 action_taken, mached_type 결정
 * - 정책에 없는 경우 Ai 질의(url_classification_client모듈)
 * - TODO: 현재는 정확한 메인도메인과 매칭되는 경우만 정책에서 찾을수 있고 나머지 모두 AI 질의하게 되어서 병목 발생 가능성 높음
 *         (Local Cache 사용로직 추가 : PolicyData에 ai_cache_list[]필드 추가
 *          , 비동기 처리(별도 전담 스레드) 관리)
 */

#include "policy_checker.h"
#include "policy_manager.h"
#include "url_classification_client.h"

int check_domain(ParseMeta* p_meta)
{
    if (p_meta == NULL) 
    {
        LOG_ERROR("check_domain: p_meta is NULL");
        return -1;
    }
    
    if (p_meta->domain[0] == '\0') 
        return 1;
    
    POLICYRESULT result = observe_policy(p_meta);

    switch (result) 
    {
        case POLICY_UNKNOWN :
            p_meta->action_taken = POLICY_UNKNOWN;
            p_meta->matched_type = 3;
            break;

        case POLICY_SAFE :
            // 도메인은 안전하지만, 특정 위험 확장자 접근 시 AI 교차 검증
            if (strstr(p_meta->path, ".exe") != NULL || strstr(p_meta->path, ".sh") != NULL) 
            {
                LOG_INFO("화이트리스트 도메인이나, 위험 파일 접근으로 AI 교차 검증 수행: %s", p_meta->request_url);
                p_meta->action_taken = POLICY_UNKNOWN; // 강제로 AI 검사 대상으로 변경
            }
            else 
            {
                p_meta->action_taken = POLICY_SAFE;
            }
            break;

        case POLICY_WARNING :
            p_meta->action_taken = POLICY_WARNING;
            break;

        case POLICY_BLOCK :
            p_meta->action_taken = POLICY_BLOCK;
            break;
            
        case POLICY_END :                        // 가변인자 전송 에러 등
            LOG_ERROR("정책 조회 실패");
            p_meta->action_taken = POLICY_BLOCK;
            return -1;
    }

    return 0;
}