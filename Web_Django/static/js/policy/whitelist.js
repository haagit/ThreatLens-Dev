// 화이트리스트 페이지 전용 js 모음 예정

// static/js/pages/whitelist.js


/* --- 실시간 중복 체크 공통 함수 --- */
function checkWhiteDomainDuplication(inputElement, feedbackElement, currentPolicyId = "") {
    const val = inputElement.value.trim();
    if (val === "") {
        feedbackElement.textContent = "";
        inputElement.classList.remove('is-invalid', 'is-valid');
        return;
    }

    let url = `/policy/whitelist/check-duplicate/?domain=${encodeURIComponent(val)}`;
    if (currentPolicyId) url += `&exclude_id=${encodeURIComponent(currentPolicyId)}`;

    fetch(url)
        .then(response => response.json())
        .then(data => {
            if (data.is_duplicate) {
                if (feedbackElement) {
                    feedbackElement.textContent = "⚠️ 이미 등록된 도메인입니다.";
                    feedbackElement.className = "small mt-1 text-danger";
                }
                inputElement.classList.add('is-invalid');
                inputElement.classList.remove('is-valid');
            } else {
                if (feedbackElement) {
                    feedbackElement.textContent = "✅ 등록 가능한 도메인입니다.";
                    feedbackElement.className = "small mt-1 text-success";
                }
                inputElement.classList.add('is-valid');
                inputElement.classList.remove('is-invalid');
            }
        });
}

/**
 * [함수] 데이터 유효성 검사 및 서버 저장 로직
 * @param {string} mode - 'add' (등록) 또는 'edit' (수정)
 */
function validateAndSaveWhitelist(mode, btn) {
    // 1) 폼 찾기: 클릭된 버튼(btn)에서 가장 가까운 form 요소를 찾습니다.
    // 만약 btn이 없으면(직접 호출 등) 기존처럼 ID로 찾습니다.
    const form = btn ? btn.closest('form') : document.getElementById((mode === 'add') ? 'add-policy-form' : 'edit-policy-form');
    
    if (!form) {
        alert("시스템 오류: 폼을 찾을 수 없습니다.");
        return;
    }

    // 2) 폼 내부에서 name 속성으로 입력 요소 찾기 (ID가 중복되어도 name으로 찾으면 정확함)
    const policyNameInput = form.querySelector('[name="policy_name"]');
    const domainInput = form.querySelector('[name="domain"]');
    const descriptionInput = form.querySelector('[name="description"]');
    const regDateInput = form.querySelector('[name="reg_date"]');

    // 값 수집
    const policyName = policyNameInput ? policyNameInput.value.trim() : "";
    const domain = domainInput ? domainInput.value.trim() : "";

    // 3) 필수 입력값 검증
    if (!policyName) { 
        alert("정책 이름을 입력해주세요!"); 
        if (policyNameInput) policyNameInput.focus();
        return; 
    }
    if (!domain) { 
        alert("도메인을 입력해주세요!"); 
        if (domainInput) domainInput.focus();
        return; 
    }

    // 4) 중복 체크 통과 여부 검증 (클래스 기반)
    if (domainInput && domainInput.classList.contains('is-invalid')) {
        alert("⚠️ 이미 등록된 도메인입니다. 다른 도메인을 입력해주세요.");
        domainInput.focus();
        return;
    }

    // 5) 최종 저장 확인 및 서버 전송
    const msg = (mode === 'add') ? "새 정책을 등록 하시겠습니까?" : "정책을 수정 하시겠습니까?";

    if (confirm(msg)) {
        // 버튼 상태 변경 (중복 클릭 방지)
        if (btn) {
            btn.disabled = true;
            btn.innerHTML = `<span class="spinner-border spinner-border-sm me-2"></span>처리 중...`;
        }

        const formData = new FormData(form);

        // CSRF 토큰 가져오기 (더 확실한 방법)
        const csrfToken = form.querySelector('[name=csrfmiddlewaretoken]') ? 
                          form.querySelector('[name=csrfmiddlewaretoken]').value : 
                          document.querySelector('[name=csrfmiddlewaretoken]').value;
        
        fetch(form.action, {
            method: 'POST',
            body: formData,
            headers: {
                // Django CSRF 토큰 처리
                'X-Requested-With': 'XMLHttpRequest',
                'X-CSRFToken': csrfToken
            }
        })
        .then(response => {
            //if (!response.ok) throw new Error('네트워크 응답 에러');
            //return response.json();
            if(!response.ok){
                return response.json().then(errData => {
                    console.error("서버 유효성 검사 실패 상세:",errData);
                    throw new Error(errData.message || '검증 오류 발생');
                })
            }
            return response.json()
        })
        .then(res => {
            // res가 undefined인 경우를 방지
            if (!res) throw new Error("서버로부터 응답 데이터를 받지 못했습니다.");
            
            if (res.status === 'success') {
                // 모달 닫기
                const modalEl = form.closest('.modal');
                if (modalEl) {
                    try {
                        // 1. Bootstrap 5 객체가 있는지 확인 후 실행
                        if (typeof bootstrap !== 'undefined' && bootstrap.Modal) {
                            const modalInstance = bootstrap.Modal.getInstance(modalEl) || new bootstrap.Modal(modalEl);
                            if (modalInstance) modalInstance.hide();
                        } 
                        // 2. 부트스트랩 객체는 없지만 jQuery가 있다면 jQuery로 닫기
                        else if (window.jQuery) {
                            $(modalEl).modal('hide');
                        }
                        // 3. 둘 다 없으면 수동으로 클래스 제거 (최후의 수단)
                        else {
                            modalEl.classList.remove('show');
                            modalEl.style.display = 'none';
                            document.body.classList.remove('modal-open');
                            const backdrop = document.querySelector('.modal-backdrop');
                            if (backdrop) backdrop.remove();
                        }
                    } catch (modalErr) {
                        console.warn("모달 닫기 중 비치명적 에러:", modalErr);
                        // 여기서 에러가 나도 catch 블록으로 전체가 넘어가지 않도록 내부에서 처리
                    }
                }
                
                // 페이지 처리
                // 리스트 UI 즉시 업데이트
                const logId = formData.get('log_id');
                // 로그 모니터링 페이지인 경우 비동기 업데이트만 수행
                if (logId && typeof reflectPolicyAdded === 'function') {
                    reflectPolicyAdded(logId, 'white');
                } else {
                    // 관리 페이지인 경우에만 새로고침
                    location.reload()
                }
                alert(res.message || "성공적으로 저장되었습니다.");
            } else {
                alert("저장 실패: " + res.message);
                if (btn) {
                    btn.disabled = false;
                    btn.innerHTML = (mode === 'add') ? "정책 추가 확인" : "정책 수정 확인";
                }
            }
        })
        .catch(err => {
            // 위에서 throw new Error 한 내용들 여기로 모임
            console.error("최종 Error:", err);
            alert("서버 통신 중 오류가 발생:" + err.message);
            if (btn) {
                btn.disabled = false;
                btn.innerHTML = (mode === 'add') ? "정책 추가 확인" : "정책 수정 확인";
            }
        });
    }
}