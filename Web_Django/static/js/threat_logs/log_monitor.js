/**
 * @file log_monitor.js
 * @description 탐지 로그 모니터링 페이지 전용 스크립트
 */
document.addEventListener("DOMContentLoaded", function() {
    // 1. Litepicker (날짜 범위 선택기) 초기화
    const dateRangeInput = document.getElementById('datepicker-range');
    if (dateRangeInput) {
        // 기존 인스턴스가 있다면 파괴 (중복 초기화 방지)
        if (window.dateRangePicker) {
            window.dateRangePicker.destroy();
        }

        window.dateRangePicker = new Litepicker({
            element: dateRangeInput,
            singleMode: false,      // 범위 선택 모드
            numberOfColumns: 2,     // 2달치 달력 표시
            numberOfMonths: 2,
            allowRepick: true,
            autoApply : true,      // 날짜 선택시 즉시 인풋에 적용
            module: ['ranges'],   // 범위 선택 모듈 명시
            //format: 'YYYY-MM-DD',   // 서버의 parse_date가 인식하는 포맷
            dropdowns: {
                minYear: 2025,
                maxYear: null,
                months: true,
                years: true
            },
            setup: (picker) => {
                picker.on('selected', (date1, date2) => {
                    console.log("기간 선택 완료:", date1.format('YYYY-MM-DD'), "-", date2.format('YYYY-MM-DD'));
                    // 1. 인풋에 값을 강제로 고정 (바깥 클릭 시 초기화 방지)
                    dateRangeInput.value = `${date1.format('YYYY-MM-DD')} - ${date2.format('YYYY-MM-DD')}`;
                    
                    // 2. 부드럽게 닫기 (하나만 남는 현상 방지)
                    setTimeout(() => {
                        picker.hide();
                    }, 50);
                });
                // 달력 바깥 클릭 시 초기화되는 현상 방어
                picker.on('hide', () => {
                    // 아무것도 선택하지 않고 닫았을 때 인풋이 비어있다면 유지, 
                    // 값이 있다면 그대로 두도록 함
                    if (!dateRangeInput.value.includes(' - ')) {
                        // 선택이 불완전할 때만 초기화하거나 이전 값 복구 로직 필요 시 여기에 작성
                    }
                });
            }
        });
    }

    // 2. 검색 폼 제출 비동기 처리
    const searchForm = document.getElementById('searchForm');
    if (searchForm) {
        searchForm.addEventListener('submit', function(e) {
            e.preventDefault(); // 새로고침 방지

            // URL 쿼리 스트링 생성
            const formData = new FormData(this);
            const params = new URLSearchParams();
            
            formData.forEach((value, key) => {
                if (value && value !== 'all') {
                    params.append(key, value);
                }
            });

            const queryString = params.toString();
            updateLogTable(queryString); // 비동기 업데이트 함수 호출
        });
    }

    // 3. 페이지네이션 클릭 비동기 처리 (이벤트 위임)
    document.addEventListener('click', function(e) {
        const pageLink = e.target.closest('.pagination .page-link');
        if (pageLink) {
            e.preventDefault();
            const url = pageLink.getAttribute('href');
            if (url && url !== '#') {
                const queryString = url.split('?')[1] || "";
                updateLogTable(queryString);
            }
        }
    });
    
    // 4. 브라우저 뒤로 가기/앞으로 가기 대응
    window.addEventListener('popstate', function() {
        // 주소창의 쿼리스트링(? 뒤의 내용)을 가져와서 테이블만 다시 로드
        const params = new URLSearchParams(window.location.search);
        updateLogTable(params.toString());
    });


}); // DOMContentLoad

/**
 * [비동기 업데이트] 테이블 데이터만 서버에서 가져와 교체
 */
function updateLogTable(queryString) {
    // 1. ID 선택자로 변경 (더 정확함)
    const tableContainer = document.getElementById('log-table-container'); 
    if (!tableContainer) return;
    
    tableContainer.style.opacity = '0.5';

    fetch(`${window.location.pathname}?${queryString}`, {
        headers: {
            'X-Requested-With': 'XMLHttpRequest'
        }
    })
    .then(response => {
        if (!response.ok) throw new Error('Network response was not ok');
        return response.text();
    })
    .then(html => {
        // 2. 서버가 이미 _log_table.html(조각)을 보내주므로 바로 교체 가능
        tableContainer.innerHTML = html;
        tableContainer.style.opacity = '1';

        // 3. URL 업데이트
        const newRelativePathQuery = window.location.pathname + (queryString ? '?' + queryString : '');
        history.pushState(null, '', newRelativePathQuery);

        // 4. 테이블이 교체된 후 필요한 초기화 (예: 체크박스 전체 선택 이벤트 재연결 등)
        // reInitializeTableEvents(); 
    })
    .catch(err => {
        console.error("데이터 로드 실패:", err);
        tableContainer.style.opacity = '1';
        alert("데이터를 불러오는 중 오류가 발생했습니다.");
    });
}

function handleLogRowClick(event, logId) {
    // 1. 이미 TD에서 stopPropagation을 했지만, 혹시 모를 버튼/링크 클릭 방어
    if (event.target.closest('button, a, input')) return;

    // 2. 체크박스 영역이 아닌 곳을 눌렀을 때만 상세 모달 호출
    openLogDetail(logId);
}

/**
 * [상세 조회] 테이블 행 클릭 시 모달 로드
 * @param {number} logId 
 */
function openLogDetail(logId) {
    // 1. 상세 데이터를 가져올 API URL (html에서 정의한 변수 활용)
    let detailUrl = LOG_DETAIL_BASE_URL_TEMPLATE.replace('0', logId);
    // .../0/ 이 템플릿 변수인경우 replace후 중복 슬래시 여지 있어 정규식 처리 고려
    // detailUrl.replace(/\/+$/, '') + '/'
    if(!detailUrl.endsWith('/')){
        detailUrl += '/';
    }
    console.log("요청 URL:", detailUrl);
    fetch(detailUrl)
        .then(response => { 
            if (!response.ok) throw new Error('네트워크 응답이 좋지 않습니다');
            return response.json(); 

        })
        .then(res => {
            if (res.status === 'success') {
                const data = res.data;
                const mType = parseInt(data.matched_type);
                const addWhiteBtn = document.getElementById('btn-add-whitelist');
                const addBlackBtn = document.getElementById('btn-add-blacklist');
                
                // 1. 기본 식별 및 시간 정보
                document.getElementById('modal-log-id-display').innerText = `#${data.log_id}`;
                document.getElementById('modal-detected-at').innerText = data.detected_at;
                document.getElementById('modal-policy-id').innerText = data.policy_id || 'N/A';

                // 2. 네트워크 5-Tuple 및 L2 정보
                document.getElementById('modal-src-ip').innerText = data.src_ip;
                document.getElementById('modal-dst-ip').innerText = data.dst_ip;
                document.getElementById('modal-src-port').innerText = data.src_port;
                document.getElementById('modal-dst-port').innerText = data.dst_port;
                document.getElementById('modal-src-mac').innerText = data.src_mac;
                document.getElementById('modal-dst-mac').innerText = data.dst_mac;
                document.getElementById('modal-ttl').innerText = data.ttl;

                // 3. 프로토콜 변환 (IANA 표준 번호 대응)
                const protocolMap = { 6: 'TCP', 17: 'UDP', 1: 'ICMP' };
                document.getElementById('modal-protocol').innerText = protocolMap[data.protocol] || `RAW(${data.protocol})`;

                // 4. 조치 결과 변환 (1: 안전, 2: 경고, 3: 차단)
                const actionMap = { 1: '안전(Pass)', 2: '경고(Alert)', 3: '차단(Drop)' };
                document.getElementById('modal-action-taken-str').innerText = actionMap[data.action_taken] || '미정';

                // 5. 콘텐츠 정보
                document.getElementById('modal-domain').innerText = data.domain || '-';
                document.getElementById('modal-request-url').innerText = data.request_url || '-';
                document.getElementById('modal-description').innerText = data.description || '상세 메모 없음';


                // 6. 동적 섹션 처리 (AI vs 정책) ---
                const aiRow = document.getElementById('row-ai-analysis');
                const policyRow = document.getElementById('row-policy-detail');
                const policyDescRow = document.getElementById('row-policy-desc-area');
                if (mType === 3) {
                    // AI 분석일 때 -> 화이트/블랙 둘 다 등록 가능해야 함
                    if(aiRow) aiRow.classList.remove('d-none');
                    if(policyRow) policyRow.classList.add('d-none');
                    if(policyDescRow) policyDescRow.classList.add('d-none');
                    if (addWhiteBtn) addWhiteBtn.classList.remove('d-none');
                    if(addBlackBtn) addBlackBtn.classList.remove('d-none');

                    document.getElementById('modal-ai-score').innerText = parseFloat(data.ai_score).toFixed(2);
                    document.getElementById('modal-threshold').innerText = parseFloat(data.threshold).toFixed(2);
                    document.getElementById('modal-ai-version').innerText = data.ai_version;
                    document.getElementById('modal-matched-type-str').innerText = 'AI 분석 탐지';
                } 
                else if (mType === 1) {
                    // 화이트리스트일 때 -> 블랙리스트 추가 버튼만 보여야 함
                    if(aiRow) aiRow.classList.add('d-none');
                    if(policyRow) policyRow.classList.remove('d-none');
                    if(policyDescRow) policyDescRow.classList.remove('d-none');
                    if(addWhiteBtn) addWhiteBtn.classList.add('d-none');
                    if(addBlackBtn) addBlackBtn.classList.remove('d-none');

                    document.getElementById('modal-matched-type-str').innerText = '화이트리스트 매칭';
                    
                    if (data.policy_detail) {
                        document.getElementById('modal-policy-name').innerText = data.policy_detail.policy_name;
                        document.getElementById('modal-policy-creator').innerText = data.policy_detail.creator_name;
                        document.getElementById('modal-policy-created-at').innerText = data.policy_detail.created_at || '';
                        document.getElementById('modal-policy-desc').innerText = data.policy_detail.policy_description;
                    }
                }
                else {
                    // 블랙리스트일 때 -> 화이트리스트 추가 버튼만 보여야 함
                    if(aiRow) aiRow.classList.add('d-none');
                    if(policyRow) policyRow.classList.remove('d-none');
                    if(policyDescRow) policyDescRow.classList.remove('d-none');
                    if(addBlackBtn) addBlackBtn.classList.add('d-none');
                    if(addWhiteBtn) addWhiteBtn.classList.remove('d-none');

                    document.getElementById('modal-matched-type-str').innerText = '블랙리스트 매칭';
                    if (data.policy_detail) {
                        document.getElementById('modal-policy-name').innerText = data.policy_detail.policy_name;
                        document.getElementById('modal-policy-creator').innerText = data.policy_detail.creator_name;
                        document.getElementById('modal-policy-created-at').innerText = data.policy_detail.created_at || '';
                        document.getElementById('modal-policy-desc').innerText = data.policy_detail.policy_description;
                    }
                }

                // 3. 부트스트랩 모달 띄우기
                const detailModalEl = document.getElementById('modal-log-detail');
                if (detailModalEl) {
                    // Tabler 환경에서 부트스트랩 객체를 찾는 가장 안전한 방법
                    // 없다면 jQuery를 통해 실행 (Tabler가 jQuery 환경을 지원하므로 가장 안전)
                    try {
                        $(detailModalEl).modal('show');
                    } catch (e) {
                        console.error("모달 실행 실패:", e);
                    }
                }
            } else {
                alert(res.message);
            }
        })
        .catch(err => {
            console.error("상세 정보 로드 실패:", err);
            alert("로그 정보를 불러오는 중 오류가 발생했습니다. 브라우저 콘솔(F12)을 확인하세요.");
        }); // catch는 네트워크 응답만 처리 
}


/**
 * 로그 상세 모달에서 화이트리스트 등록 모달로 데이터를 넘겨주는 함수
 */
function transferDataToWhitelist() {
    // 1. 추가 폼 가져오기 (HTML의 form_id='add-form-white'에 맞춤)
    const form = document.getElementById('add-form-white');
    if (!form) {
        console.error("화이트리스트 등록 폼을 찾을 수 없습니다.");
        return;
    }

    // 2. 상세 모달(modal-log-detail) 정보 가져오기
    const domain = document.getElementById('modal-domain').innerText.trim();
    const logId = document.getElementById('modal-log-id-display').innerText.replace('#', '');
    const aiScore = document.getElementById('modal-ai-score').innerText.trim();
    const matchedTypeStr = document.getElementById('modal-matched-type-str').innerText;
    
    // 탐지 유형 변환
    let matchedTypeCode = '3';
    if (matchedTypeStr.includes('블랙')) matchedTypeCode = '2';
    else if (matchedTypeStr.includes('화이트')) matchedTypeCode = '1';

    if (!domain || domain === '-') {
        alert("등록 가능한 도메인 정보가 없습니다.");
        return;
    }

     //3. 필드 값 채우기 (form 객체 활용)
    form.querySelector('#add-log-id').value = logId;
    form.querySelector('#add-matched-type').value = matchedTypeCode;
    form.querySelector('#add-ai-score').value = aiScore;

    const domainField = form.querySelector('#add-domain');
    const nameField = form.querySelector('#add-policy-name');
    const memoField = form.querySelector('#add-memo');
    const regDateField = form.querySelector('#add-reg-date');

    if (domainField) domainField.value = domain;
    if (nameField) nameField.value = `허용_${domain}_#${logId}`;
  
    if (memoField) {
        if (matchedTypeCode === '3') {
            // AI가 위험하다고 판단했으나 사용자가 안전하다고 판단하여 추가하는 경우
            memoField.value = `[AI 분석 교정] AI 점수(${aiScore})확인. 정상 도메인으로 확인됨.\n(로그 ID: ${logId})`;
        } else if (matchedTypeCode === '2') {
            // 블랙리스트에 걸렸으나 오탐인 경우
            memoField.value = `[정책 교정] 블랙리스트(Type 2) 오탐으로 인해 화이트리스트로 전환.\n(로그 ID: ${logId})`;
        } else {
            // 혹시나 모를 예외 상황 (이미 화이트인 경우 등)
            memoField.value = `[데이터 확인] 기존 화이트리스트 로그(ID: ${logId}) 기반으로 재등록 시도`;
        }
    }

    if (regDateField) {
        const now = new Date().toLocaleString();
        regDateField.value = now; 
    }
    // const now = new Date();
    // const offset = now.getTimezoneOffset() * 60000;
    // const localISOTime = new Date(now - offset).toISOString().slice(0, 16).replace('T', ' ');
    // regDateField.value = localISOTime;

    try {
        // 상세 모달 닫기
        $('#modal-log-detail').modal('hide');

        // 상세 모달이 완전히 닫힌 뒤에 새 모달을 띄우는 것.
        setTimeout(() => {
            const addModalEl = document.getElementById('modal-add-white');
            if (addModalEl) {
                $(addModalEl).modal('show'); 
            }
        }, 300); 

    } catch (e) {
        console.error("모달 제어 에러:", e);
    }
    // 5. 중복 체크 트리거 (에러 방지를 위해 변수 확인 후 실행)
    if (domainField) {
        checkWhiteDomainDuplication(domainField, null, "");
    }
}

/**
 * 로그 상세 모달에서 블랙리스트 등록 모달로 데이터를 넘겨주는 함수
 */
function transferDataToBlacklist() {

    // 1. 현재 상세 모달 데이터 추출 (안전하게 존재 여부 체크)
    const domainEl = document.getElementById('modal-domain');
    const logIdEl = document.getElementById('modal-log-id-display');
    const aiScoreEl = document.getElementById('modal-ai-score');
    const matchedTypeEl = document.getElementById('modal-matched-type-str');
    const urlEl = document.getElementById('modal-url');
    const policyIdEl = document.getElementById('modal-matched-policy-id');

    if (!domainEl || domainEl.innerText.trim() === '-' || domainEl.innerText.trim() === "") {
        alert("등록 가능한 도메인 정보가 없습니다.");
        return;
    }

    const domain = domainEl.innerText.trim();
    const logId = logIdEl ? logIdEl.innerText.replace('#', '').trim() : 'N/A';
    const aiScore = aiScoreEl ? aiScoreEl.innerText.trim() : '0.00';
    const matchedTypeStr = matchedTypeEl ? matchedTypeEl.innerText : '';
    const fullUrl = urlEl ? urlEl.innerText.trim() : '정보 없음';
    const oldPolicyId = policyIdEl ? policyIdEl.innerText.trim() : null;

    // 탐지 유형 판단
    let matchedTypeCode = '3';
    if (matchedTypeStr.includes('블랙')) matchedTypeCode = '2';
    else if (matchedTypeStr.includes('화이트')) matchedTypeCode = '1';

    // 2. 블랙리스트 모달 필드 채우기 
    const blackModal = document.getElementById('modal-add-blacklist'); // 블랙리스트 모달의 최상위 ID
    if (!blackModal) {
        console.error("블랙리스트 등록 모달(#modal-add)을 찾을 수 없습니다.");
        return;
    }

    // blackModal 안에서만 ID를 찾음 (중복 ID 문제 해결)
    const domainField = blackModal.querySelector('#add-blacklist-domain');
    const nameField = blackModal.querySelector('#add-blacklist-policy-name');
    const blackMemo = blackModal.querySelector('#add-memo');
    const categoryField = blackModal.querySelector('#add-category');
    const dangerField = blackModal.querySelector('#add-danger-level');
    const sourceHidden = blackModal.querySelector('#add-created-source');
    const aiSwitch = blackModal.querySelector('#ai-source-switch');
    const regDateField = blackModal.querySelector('#add-reg-date-black');

    // 블랙리스트 폼에 "기존 화이트리스트 삭제 연동"을 위한 hidden 필드 추가 (HTML에 미리 선언 권장)
    let linkedOldPolicy = blackModal.querySelector('#add-linked-old-policy-id');
    if (!linkedOldPolicy) {
        linkedOldPolicy = document.createElement('input');
        linkedOldPolicy.type = 'hidden';
        linkedOldPolicy.id = 'add-linked-old-policy-id';
        linkedOldPolicy.name = 'linked_old_policy_id';
        blackModal.querySelector('form').appendChild(linkedOldPolicy);
    }
    linkedOldPolicy.value = (matchedTypeCode === '1') ? oldPolicyId : ""; // 화이트일 때만 ID 저장

    // 기본 값 세팅
    if (domainField) domainField.value = domain;
    if (nameField) nameField.value = `차단_${domain}_#${logId}`;
    if (categoryField) categoryField.value = "Malware"; // 로그 기반 등록은 주로 악성코드로 기본값 세팅
    if (dangerField) dangerField.value = "2"; // 로그에서 블랙 등록 시 '차단(2)'을 기본값으로 권장
    

    // 현재 시간 세팅 (등록 일시 표시용)
    if (regDateField) {
        const now = new Date().toLocaleString();
        regDateField.value = now;
    }

    // 3. 메모 작성
    if (blackMemo) {
        let reasonText = "";
        if (matchedTypeCode === '3') {
            reasonText = `[AI 미탐 교정] AI 점수(${aiScore})가 낮으나 실제 위협 확인.`;
        } else if (matchedTypeCode === '1') {
            reasonText = `[정책 교정] 기존 화이트리스트(ID: ${oldPolicyId}) 오탐으로 인해 블랙리스트 전환.\n※ 기존 화이트리스트 정책은 '삭제 대기' 상태로 변경됩니다.`;
        } else {
            reasonText = `[정책 확인] 기존 블랙리스트 탐지(ID: ${logId}) 기반 재등록`;
        }
        blackMemo.value = `대상 도메인: ${domain}\n`+
                          `전체 URL: ${fullUrl}\n` + 
                          `(로그 ID: ${logId})` +
                          `${reasonText}`
    }

    // 4. 등록 출처 세팅 (로그 기반은 시스템 추천이므로 AI 자동 생성으로 세팅)
    if (aiSwitch && sourceHidden) {
        aiSwitch.checked = true; // 스위치 ON
        sourceHidden.value = "2"; // AI 생성 코드
        // 만약 policy_utils.js에 handleSourceChange가 있다면 트리거
        if (typeof handleSourceChange === 'function') {
            handleSourceChange(aiSwitch);
        }
    }

    // 5. 모달 교체 로직 
    try {
        // 상세 모달 닫기
        $('#modal-log-detail').modal('hide');

        // 상세 모달이 완전히 닫힌 뒤에 새 모달을 띄우는 것.
        setTimeout(() => {
            const addModalEl = document.getElementById('modal-add-blacklist');
            if (addModalEl) {
                $(addModalEl).modal('show'); // 질문하신 스타일 적용!
            }
        }, 300); 

    } catch (e) {
        console.error("모달 제어 에러:", e);
    }
    // 5. 중복 체크 트리거 (에러 방지를 위해 변수 확인 후 실행)
    if (domainField) {
        domainField.dispatchEvent(new Event('input'));
    }
}

/**
 * 정책 등록 성공 후 리스트의 UI를 즉시 업데이트
 * @param {string} logId - 업데이트할 로그 ID
 * @param {string} type - 'white' 또는 'black'
 */
function updateLogListUI(logId, type) {
    const row = document.getElementById(`log-row-${logId}`);
    if (!row) return;

    // 1. 탐지 유형 텍스트 및 배치 업데이트
    const typeCell = row.querySelector('.matched-type-cell'); // 클래스로 선택
    if (typeCell) {
        if (type === 'white') {
            typeCell.innerHTML = '<span class="badge bg-green-lt">화이트리스트(교정)</span>';
        } else {
            typeCell.innerHTML = '<span class="badge bg-red-lt">블랙리스트(교정)</span>';
        }
    }

    // 2. 행 배경색 변경 (강조 효과)
    row.style.transition = 'background-color 0.5s';
    row.style.backgroundColor = 'rgba(var(--tblr-primary-rgb), 0.05)';
    
    // 3. 이미 정책이 적용되었으므로 상세 보기 버튼 외에 알림 아이콘 추가 등
    console.log(`Log #${logId} UI updated to ${type}list.`);
}
/**
 * 정책 등록 성공 후 호출할 UI 처리
 * 리스트 새로고침 없이 해당 행만 업데이트
 */
function reflectPolicyAdded(logId, type) {
    // 1. 해당 로그의 행(tr) 찾기
    const row = document.getElementById(`log-row-${logId}`);
    if (!row) return;

    // 2. 탐지 유형 칸(td) 찾기 (matched-type-column 클래스 기준)
    const typeCell = row.querySelector('.matched-type-column');
    
    if (type === 'white') {
        typeCell.innerHTML = `<span class="badge bg-green-lt">화이트리스트 등록됨</span>`;
    } else {
        typeCell.innerHTML = `<span class="badge bg-red-lt">블랙리스트 등록됨</span>`;
    }

    // 3. 행 전체에 강조 효과
    row.classList.add('table-success'); 
    setTimeout(() => { 
        row.classList.remove('table-success');
        row.style.transition = 'background-color 1s';
        row.style.backgroundColor = 'transparent';
    }, 2000);
}
