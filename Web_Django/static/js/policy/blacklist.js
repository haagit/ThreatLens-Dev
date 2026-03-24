/**
 * @file policy_management.js
 * @description ThreatLens 블랙리스트/정책 관리 페이지 전용 스크립트
 * @details 모달 제어, Litepicker 초기화, 데이터 검증 및 서버 통신 로직 포함
 */

// 전역 변수 (중복 실행 방지 및 타이머 관리)
let domainDebounceTimer;

/**
 * 1. 초기화 로직 (페이지 로드 시)
 */
document.addEventListener('DOMContentLoaded', function() {
    // 1-1. 새로고침 시 검색 파라미터 초기화 (필요 시)
    const navEntries = performance.getEntriesByType('navigation');
    const isReload = navEntries.length > 0 && navEntries[0].type === 'reload';

    if (isReload || performance.navigation.type === 1) {
        const currentUrl = window.location.origin + window.location.pathname;
        if (window.location.search !== "") {
            window.location.href = currentUrl;
            return;
        }
    }

    // 1-2. 브라우저 알림 권한 (Secure Context 체크)
    if (window.isSecureContext) {
        if (Notification.permission !== "granted" && Notification.permission !== "denied") {
            Notification.requestPermission();
        }
    }

    // 1-3. 메인 페이지 등록일 범위 달력 초기화
    const rangePickerEl = document.getElementById('datepicker-range');
    if (rangePickerEl) {
        window.dateRangePicker = new Litepicker({
            element: rangePickerEl,
            singleMode: false,
            numberOfColumns: 2,
            numberOfMonths: 2,
            format: 'YYYY-MM-DD',
            setup: (picker) => {
                picker.on('selected', () => {
                    // 1. 달력을 명시적으로 숨김 (하나만 남는 현상 방지)
                    picker.hide();

                    // 2. 약간의 지연 시간을 주어 라이브러리가 값을 인풋에 채울 시간을 줌
                    setTimeout(() => {
                        const form = rangePickerEl.form;
                        if (form) {
                            console.log("범위 선택 완료, 폼을 제출합니다.");
                            form.submit();
                        }
                    }, 100);
                });
            }
        });
    }

    // 1-4. 임시 정책 필터 스위치 상태 복구
    const tempCheckLoad = document.getElementById('isTemporaryCheck');
    if (tempCheckLoad && tempCheckLoad.checked) {
        initFilterDatePicker();
    }

    // 1-5. AI 탐지 정책 스위치 로직 (필터링용)
    const isAiCheck = document.getElementById('isAiSourceCheck');
    const creatorSelect = document.getElementById('creatorSelect');
    if (isAiCheck && creatorSelect) {
        const updateCreatorState = () => {
            if (isAiCheck.checked) {
                creatorSelect.value = "";
                creatorSelect.disabled = true;
                creatorSelect.classList.add('bg-light');
            } else {
                creatorSelect.disabled = false;
                creatorSelect.classList.remove('bg-light');
            }
        };
        isAiCheck.addEventListener('change', updateCreatorState);
        updateCreatorState();
    }

    // 1-6. 모달 시간 선택(시/분) 옵션 생성
    initTimeOptions();
    
    // 1-7. 이벤트 리스너 등록
    initEventListeners();
});

/**
 * 2. 이벤트 리스너 통합 관리
 */
function initEventListeners() {
    // 시/분 변경 시 hidden input 업데이트
    const timeElements = [
        'expired-hour', 'expired-minute', 
        'edit-expired-hour', 'edit-expired-minute'
    ];
    timeElements.forEach(id => {
        const el = document.getElementById(id);
        if (el) {
            el.addEventListener('change', () => {
                const mode = id.startsWith('edit') ? 'edit' : 'add';
                mode === 'edit' ? updateEditFinalDateTime() : updateFinalDateTime();
            });
        }
    });

    // 도메인 중복 체크 (디바운싱 적용)
    const setupDupeCheck = (inputId, feedbackId, isEdit = false) => {
        const input = document.getElementById(inputId);
        const feedback = document.getElementById(feedbackId);
        if (input) {
            input.addEventListener('input', () => {
                clearTimeout(domainDebounceTimer);
                domainDebounceTimer = setTimeout(() => {
                    const policyId = isEdit ? document.getElementById('edit-policy-id')?.value : "";
                    checkDomainDuplication(input, feedback, policyId);
                }, 300);
            });
        }
    };
    setupDupeCheck('add-domain', 'add-domain-feedback');
    setupDupeCheck('edit-domain', 'edit-domain-feedback', true);

    // [추가 모달] 열릴 때 초기화
    const modalAdd = document.getElementById('modal-add-blacklist');
    if (modalAdd) {
        modalAdd.addEventListener('shown.bs.modal', function () {
            setTimeout(() => {
                setCurrentTime('add-reg-date-black'); // common.js 함수 활용
                // 검색어 자동 동기화
                const sDomain = document.querySelector('input[name="domain"]')?.value;
                const sPolicy = document.querySelector('input[name="policy_name"]')?.value;
                if (sDomain) document.getElementById('add-domain').value = sDomain;
                if (sPolicy) document.getElementById('add-policy-name').value = sPolicy;
            }, 100);
        });
    }

    // [수정 모달] 열릴 때 데이터 바인딩
    const modalEdit = document.getElementById('modal-edit');
    if (modalEdit) {
        modalEdit.addEventListener('show.bs.modal', function (event) {
            setCurrentTime('edit-reg-date');
            
            const button = event.relatedTarget;
            const row = (button && button.closest) ? button.closest('tr') : document.querySelector('tr.active-row');
            if (!row) return;

            const d = row.dataset;
            // 기본 데이터 채우기
            const fields = {
                'edit-policy-id': d.policyId,
                'edit-policy-name': d.policyName,
                'edit-domain': d.domain,
                'edit-regex-pattern': d.regex,
                'edit-category': d.category,
                'edit-memo': d.description,
                'edit-is-apply': d.isApply,
                'edit-danger-level': d.dangerLevel,
                'edit-time-zone': d.timeZone
            };
            Object.keys(fields).forEach(id => {
                const el = document.getElementById(id);
                if (el) el.value = fields[id] || "";
            });

            // 임시 차단 및 만료 시간 처리
            const expireArea = document.getElementById('edit-expire-date-area');
            const isTemp = d.isTemporary === "1";
            modalEdit.querySelector(`input[name="is_temporary"][value="${isTemp ? '1' : '0'}"]`).checked = true;
            expireArea.style.display = isTemp ? 'block' : 'none';

            if (isTemp && d.expiredAt && d.expiredAt !== "None") {
                const [datePart, timePart] = d.expiredAt.split(' ');
                const [hour, minute] = (timePart || "00:00").split(':');
                
                document.getElementById('edit-expired-at-display').value = datePart;
                document.getElementById('edit-expired-hour').value = hour;
                document.getElementById('edit-expired-minute').value = minute;
                document.getElementById('edit-final-expired-at').value = `${datePart} ${hour}:${minute}:00`;
                
                setTimeout(() => initEditModalDatePicker(), 100);
            }

            // 출처 스위치 UI 업데이트
            updateSourceSwitchUI('edit', d.createdSource);

            // 관련 로그 페이지 이동
            const logBtn = document.getElementById('edit-modal-log-link');
            if (logBtn) {
                const pid = d.policyId;
                
                // 로그 페이지 URL에 policy_id를 쿼리 스트링으로 붙여서 이동
                logBtn.href = `/threat_logs/logs/?policy_id=${pid}`;                
                
                // 만약 도메인 또는 정규식패턴으로 로그페이지 조회하고 싶은 경우
                // logPageUrl += `&domain=${encodeURIComponent(domain)}`;
                // 정규식이 존재한다면 request_url 파라미터로 전달 (로그 뷰에서 처리 가능하도록 부분일치나 정규식매칭쿼리 수정 필요)
                // if (regex && regex !== "None" && regex.trim() !== "") {
                //     logPageUrl += `&search_type=request_url&search_keyword=${encodeURIComponent(regex)}`;
                // }
            }
        });
    }

}

/**
 * 3. 날짜 및 시간 제어 함수
 */
function initTimeOptions() {
    const sets = [
        { h: 'expired-hour', m: 'expired-minute' },
        { h: 'edit-expired-hour', m: 'edit-expired-minute' }
    ];
    sets.forEach(set => {
        const hEl = document.getElementById(set.h);
        const mEl = document.getElementById(set.m);
        if (!hEl || !mEl) return;
        hEl.innerHTML = ''; mEl.innerHTML = ''; // 초기화
        for (let i = 0; i < 24; i++) hEl.add(new Option(i.toString().padStart(2, '0'), i.toString().padStart(2, '0')));
        for (let i = 0; i <= 50; i += 10) mEl.add(new Option(i.toString().padStart(2, '0'), i.toString().padStart(2, '0')));
    });
}

// 최종 만료 일시 문자열 조합
function updateFinalDateTime(mode = 'add') {
    const prefix = mode === 'edit' ? 'edit-' : '';
    const dateId = mode === 'edit' ? 'edit-expired-at-display' : 'add-expired-at';
    const hourId = mode === 'edit' ? 'edit-expired-hour' : 'expired-hour';
    const minId = mode === 'edit' ? 'edit-expired-minute' : 'expired-minute';
    const finalId = mode === 'edit' ? 'edit-final-expired-at' : 'final-expired-at';

    const date = document.getElementById(dateId).value;
    const hour = document.getElementById(hourId).value;
    const minute = document.getElementById(minId).value;
    const finalInput = document.getElementById(finalId);

    if (date && finalInput) {
        finalInput.value = `${date} ${hour}:${minute}`;
        console.log(`${mode} 최종 시간:`, finalInput.value);
    }
}
function updateEditFinalDateTime() { updateFinalDateTime('edit'); }

// 달력 초기화 함수들
function initFilterDatePicker() {
    const el = document.getElementById('expiry-datepicker');
    if (el && !el.classList.contains('picker-init')) {
        new Litepicker({
            element: el,
            singleMode: false,
            numberOfColumns: 2,
            numberOfMonths: 2,
            format: 'YYYY-MM-DD',
            setup: (picker) => {
                picker.on('selected', () => {
                    // 1. 달력을 명시적으로 숨김 (하나만 남는 현상 방지)
                    picker.hide();

                    // 2. 약간의 지연 시간을 주어 라이브러리가 값을 인풋에 채울 시간을 줌
                    setTimeout(() => {
                        const form = rangePickerEl.form;
                        if (form) {
                            console.log("범위 선택 완료, 폼을 제출합니다.");
                            form.submit();
                        }
                    }, 100);
                });
            }
        });
        el.classList.add('picker-init');
    }
}

function initModalDatePicker() {
    const el = document.getElementById('add-expired-at');
    if (el && !el.classList.contains('picker-init')) {
        new Litepicker({
            element: el,
            singleMode: true,
            format: 'YYYY-MM-DD',
            minDate: new Date(),
            setup: (picker) => { picker.on('selected', () => updateFinalDateTime('add')); }
        });
        el.classList.add('picker-init');
    }
}

function initEditModalDatePicker() {
    const el = document.getElementById('edit-expired-at-display');
    if (el && !el.classList.contains('picker-init')) {
        new Litepicker({
            element: el,
            singleMode: true,
            format: 'YYYY-MM-DD',
            minDate: new Date(),
            setup: (picker) => { picker.on('selected', () => updateEditFinalDateTime()); }
        });
        el.classList.add('picker-init');
    }
}

/**
 * 4. 정책 로직 함수 (UI 토글 및 검증)
 */
function handleSourceChange(checkbox, type = 'add') {
    updateSourceSwitchUI(type, checkbox.checked ? "2" : "1");
}

function updateSourceSwitchUI(type, value) {
    const labelId = (type === 'edit') ? 'edit-source-label' : 'source-label';
    const hiddenInputId = (type === 'edit') ? 'edit-created-source' : 'add-created-source';
    const switchId = (type === 'edit') ? 'edit-ai-source-switch' : 'add-ai-source-switch';
    
    const label = document.getElementById(labelId);
    const hiddenInput = document.getElementById(hiddenInputId);
    const aiSwitch = document.getElementById(switchId);

    if (aiSwitch) aiSwitch.checked = (value === "2");
    if (hiddenInput) hiddenInput.value = value;
    if (label) {
        if (value === "2") {
            label.innerHTML = "🤖 AI 탐지 정책";
            label.classList.replace('text-muted', 'text-purple');
        } else {
            label.innerHTML = "👤 관리자 등록";
            label.classList.replace('text-purple', 'text-muted');
        }
    }
}

function toggleExpireDate(element, mode = 'add') {
    const prefix = mode === 'edit' ? 'edit-' : '';
    const div = document.getElementById(`${prefix}expire-date-area`);
    if (element.value === '1') {
        div.style.display = 'block';
        mode === 'edit' ? initEditModalDatePicker() : initModalDatePicker();
    } else {
        div.style.display = 'none';
        const displayInput = document.getElementById(mode === 'edit' ? 'edit-expired-at-display' : 'add-expired-at');
        const finalInput = document.getElementById(mode === 'edit' ? 'edit-final-expired-at' : 'final-expired-at');
        if (displayInput) displayInput.value = "";
        if (finalInput) finalInput.value = "";
    }
}
function toggleEditExpireDate(element) { toggleExpireDate(element, 'edit'); }

/**
 * 5. 서버 통신 (API 및 폼 제출)
 */
function checkDomainDuplication(inputElement, feedbackElement, currentPolicyId = "") {
    const val = inputElement.value.trim();
    if (!val) {
        inputElement.classList.remove('is-invalid', 'is-valid');
        feedbackElement.textContent = "";
        return;
    }

    
    let url = `/policy/check-target/?domain=${encodeURIComponent(val)}`;
    if (currentPolicyId) url += `&policy_id=${encodeURIComponent(currentPolicyId)}`;

    fetch(url)
        .then(res => res.json())
        .then(data => {
            if (data.is_duplicate) {
                feedbackElement.textContent = "⚠️ 이미 등록된 도메인입니다.";
                feedbackElement.className = "small mt-1 text-danger";
                inputElement.classList.add('is-invalid');
            } else {
                feedbackElement.textContent = "✅ 등록 가능한 도메인입니다.";
                feedbackElement.className = "small mt-1 text-success";
                inputElement.classList.add('is-valid');
                inputElement.classList.remove('is-invalid');
            }
        }).catch(err => console.error("중복 체크 에러:", err));
}

function validateAndSaveBlacklist(mode, btnElement) {
    const prefix = (mode === 'add') ? 'add-blacklist' : 'edit-policy';
    const form = document.getElementById(`${prefix}-form`);
    if (!form) return;

    // 요소 존재 여부를 확인하며 안전하게 값 추출 
    // name 기반으로 변경해 ID 중복 문제 해결
    const policyNameEl = form.querySelector('[name="policy_name"]');
    const domainEl = form.querySelector('[name="domain"]');
    const regexEl = form.querySelector('[name="regex_pattern"]');
    const isTemp = form.querySelector('input[name="is_temporary"]:checked')?.value;

    const policyName = policyNameEl ? policyNameEl.value.trim() : "";
    const domain = domainEl ? domainEl.value.trim() : "";
    const regex = regexEl ? regexEl.value.trim() : "";

    // 1. 필수값 체크 (정책 이름)
    if (!policyName) { 
        alert("정책 이름을 입력해주세요."); 
        if(policyNameEl) policyNameEl.focus();
        return; 
    }

    // 2. 도메인 OR 정규식 중 하나는 필수
    if (!domain && !regex) { 
        alert("도메인 또는 정규 표현식 중 하나는 반드시 입력해야 합니다."); 
        if(domainEl) domainEl.focus();
        return; 
    }

    // 3. 임시 차단 시 만료 시간 체크
    if (isTemp === '1') {
        const finalInputId = (mode === 'add') ? 'final-expired-at' : 'edit-final-expired-at';
        const finalInput = document.getElementById(finalInputId);
        
        if (!finalInput || !finalInput.value || new Date(finalInput.value) <= new Date()) {
            alert("유효한 미래의 만료 일시를 설정해주세요.");
            return;
        }
    }

    // 4. 최종 전송
    if (confirm("저장하시겠습니까?")) {
        const linkedId = form.querySelector('#add-linked-old-policy-id')?.value;
        const logId = form.querySelector('input[name="log_id"]')?.value; // log_id 가져오기
        if (linkedId) {
            console.log("기존 화이트리스트 정책(ID: " + linkedId + ")이 삭제 대기 처리됩니다.");
        }
        
        if (btnElement) {
            btnElement.disabled = true;
            btnElement.innerHTML = `<span class="spinner-border spinner-border-sm me-2"></span>처리 중...`;
        }
        // form.submit(); -> 비동기 방식으로 변경
        // FormData 생성
        const formData = new FormData(form);

        // 비동기 fetch 전송
        fetch(form.action, {
            method: 'POST',
            body: formData,
            headers: {
                'X-Requested-With': 'XMLHttpRequest', // 서버에서 AJAX임을 인식하게 함
                'X-CSRFToken': document.querySelector('[name=csrfmiddlewaretoken]').value
            }
        })
        .then(response => response.json())
        .then(data => {
            if (data.status === 'success') {
                alert(data.message);
                
                // 모달 닫기 (Bootstrap 5 기준) bootstrap 객체 존재 여부를 확인하는 방어 코드
                const modalEl = form.closest('.modal');
                const bs = window.bootstrap || (typeof bootstrap !== 'undefined' ? bootstrap : null);
        
                if (bs && modalEl) {
                    const modal = bs.Modal.getInstance(modalEl);
                    if (modal) modal.hide();
                }
                // 로그 모니터링 페이지라면 행 업데이트
                if (typeof reflectPolicyAdded === 'function' && data.log_id) {
                    reflectPolicyAdded(data.log_id, 'black');
                } else {
                    // 일반 관리 페이지라면 페이지 새로고침
                    location.reload();
                }
            } else {
                alert("실패: " + data.message);
                if (btnElement) {
                    btnElement.disabled = false;
                    btnElement.innerHTML = "저장";
                }
            }
        })
        .catch(error => {
            console.error('Error:', error);
            alert("통신 중 오류가 발생했습니다.");
            if (btnElement) {
                btnElement.disabled = false;
                btnElement.innerHTML = "저장";
            }
        });
    }
}

/**
 * 6. 행 클릭 액션 (수정 모달 호출 전용)
 */
function handleRowClick(event, row) {
    // 1. 클릭된 요소가 체크박스, 버튼, 링크, 라벨 등 액션 요소라면 모달을 띄우지 않음
    if (event.target.closest('input, button, a, label')) return;

    // 2. 삭제(비활성화)된 정책(is-apply: -1)은 수정할 수 없으므로 무시
    // if (row.dataset.isApply === "-1") return;
    const pid = row.dataset.policyId;
    const isDeleted = row.dataset.isApply === "-1"; // 삭제대기 상태

    // 3. UI 시각적 피드백: 기존 선택된 행 하이라이트 제거 및 현재 행 추가
    document.querySelectorAll('tr.active-row').forEach(r => r.classList.remove('active-row'));
    row.classList.add('active-row');

    // 4. 상태에 따른 모달 엘리먼트 확인
    if (isDeleted) {
        // 삭제 대기 상태일 때 -> 바로 복구 함수 호출
        restorePolicy(pid);
    } else {
        const modalEl = document.getElementById('modal-edit');
        if (!modalEl) return;
        // 5. Bootstrap 객체 확인 (전역 window 객체에서 탐색)
        const bs = window.bootstrap || (typeof bootstrap !== 'undefined' ? bootstrap : null);

        if (bs) {
            try {
                const editModal = bs.Modal.getOrCreateInstance(modalEl);
                
                /**
                 * show() 메서드에 row(현재 클릭한 <tr> 객체)를 인자로 전달.
                 * 이렇게 하면 modal-edit에 걸려있는 'show.bs.modal' 이벤트 리스너가
                 * event.relatedTarget을 통해 이 row를 인식하고 데이터를 자동으로 채워줍니다.
                 */
                editModal.show(row); 
                
            } catch (e) {
                console.error("모달 표시 중 오류 발생:", e);
            }
        } else {
            // Bootstrap 객체가 없을 경우 대비 (대체 수단)
            console.warn("Bootstrap 객체를 찾을 수 없어 수동 트리거를 시도합니다.");
            const dummyBtn = document.createElement('button');
            dummyBtn.setAttribute('data-bs-toggle', 'modal');
            dummyBtn.setAttribute('data-bs-target', '#modal-edit');
            dummyBtn.style.display = 'none';
            row.appendChild(dummyBtn); // 행 내부에 임시 삽입
            dummyBtn.click();
            dummyBtn.remove();
        }
    }

}

function confirmDelete() {
    const checkedBoxes = document.querySelectorAll('.row-check:checked');
    if (checkedBoxes.length !== 1) {
        alert(checkedBoxes.length === 0 ? "삭제할 항목을 선택해주세요." : "삭제는 한 번에 1개씩만 가능합니다.");
        return;
    }

    const row = checkedBoxes[0].closest('tr');
    const pid = row.dataset.policyId;
    if (confirm(`[${pid}] 해당 정책을 삭제하시겠습니까?`)) {
        sendActionForm('delete', pid);
    }
}

function restorePolicy(pid) {
    if (!pid) {
        console.error("복구할 정책 ID가 없습니다.");
        return;
    }
    if (confirm(`[${pid}] 해당 정책을 복구하시겠습니까?`)) {
        sendActionForm('restore', pid);
    }
}

/**
 * [공통] 액션 폼 전송 유틸리티
 * @param {string} action - 'delete' 또는 'restore'
 * @param {string} pid - 정책 ID (policy_id)
 */
function sendActionForm(action, pid) {
    // 1. CSRF 토큰 확인
    const csrfToken = getCookie('csrftoken');
    if (!csrfToken) {
        alert("보안 토큰(CSRF)을 찾을 수 없습니다. 페이지를 새로고침 해주세요.");
        return;
    }
    // 2. 동적 폼 생성
    const form = document.createElement('form');
    form.method = 'POST';
    // form.action = window.location.pathname; // 현재 경로
    form.action = window.location.href; // 현재 경로

    // 3. 전송할 데이터 정의
    const data = {
        'csrfmiddlewaretoken': csrfToken,
        'action_mode': action,  // 'restore' 값이 담김
        'policy_id': pid        // 복구할 정책 ID
    };

    // 4. Input 필드 생성 및 추가
    for (const key in data) {
        if (data.hasOwnProperty(key)) {
            const input = document.createElement('input');
            input.type = 'hidden';
            input.name = key;
            input.value = data[key];
            form.appendChild(input);
        }
    }

    // 5. 폼 전송
    console.log(`[Form Submit] Action: ${action}, ID: ${pid}`);
    document.body.appendChild(form);
    form.submit();
}