/**
 * @file common.js
 * @description ThreatLens 프로젝트의 전역 공통 UI 로직 및 유틸리티 함수 관리
 * @details 공통UI 툴팁,체크박스 등 기능 / 시간설정 / 파일 내보내기
 * - 사용시 템플릿 상단에 extends가 첫번째 load static이 두번째 순서로 작성
 * - extra_js블럭 내 common.js먼저 로드 후 해당 페이지 전용 스크립트 순서로 작성
 */

// [공통 함수] 체크박스 상태에 따라 부모 <tr>에 클래스 토글
function toggleRowHighlight(checkbox) {
    const row = checkbox.closest('tr');
    if (!row) return;
    
    if (checkbox.checked) {
        row.classList.add('table-active-row');
    } else {
        row.classList.remove('table-active-row');
    }
}

/**
 * [공통 UI 초기화]
 * 페이지 로드 완료 후 실행될 초기화 로직들 (툴팁, 체크박스 등)
 */
document.addEventListener("DOMContentLoaded", function() {
    // 1. 툴팁(Tooltip) 활성화
    // Tabler(Bootstrap 기반)의 툴팁 기능을 페이지 내 
    // 모든 [data-bs-toggle="tooltip"] 요소에 적용
    try 
    {
        if (typeof bootstrap !== 'undefined') 
        {
            var tooltipTriggerList = [].slice.call(document.querySelectorAll('[data-bs-toggle="tooltip"]'))
            var tooltipList = tooltipTriggerList.map(function (tooltipTriggerEl) {
                return new bootstrap.Tooltip(tooltipTriggerEl)
            });
        } 
        else 
        {
            console.warn("Bootstrap JS가 로드되지 않아 툴팁을 건너뜁니다.");
        }
    } 
    catch (e) 
    {
        console.error("툴팁 로딩 중 오류 발생:", e);
    }

  
    // 2. 테이블 전체 선택/해제 (Check All) 및 행 강조(Highlight)
    // 헤더의 #check-all 클릭 시 해당 테이블의 모든 .row-check 체크박스 상태를 동기화
    // (ID가 'check-all'이고 클래스가 'row-check'인 경우)
    const checkAll = document.getElementById('check-all');
    if (checkAll) {
        checkAll.addEventListener('change', function() {
            const isChecked = this.checked;
            document.querySelectorAll('.row-check').forEach(cb => {
                cb.checked = isChecked;
                toggleRowHighlight(cb);
            });
        });

        // 이벤트 위임 방식 (동적 행 대응)
        document.addEventListener('change', function(e) {
            if (e.target && e.target.classList.contains('row-check')) {
                toggleRowHighlight(e.target);
                
                const all = document.querySelectorAll('.row-check');
                const checked = document.querySelectorAll('.row-check:checked');
                checkAll.checked = (all.length > 0 && all.length === checked.length);
            }
        });
    }

    // 3. 검색 폼 초기화 (Reset Custom)
    // 초기화 버튼 클릭 시 단순 비우기 외에 셀렉트 박스, 날짜 선택기(Litepicker) 등 커스텀 요소 초기화
    const resetButton = document.querySelector('button[type="reset"]');
    if (resetButton) {
        resetButton.addEventListener('click', function(e) {
            e.preventDefault(); // 기본 reset 동작(단순 비우기) 대신 커스텀 동작 수행
            const form = this.closest('form');
            if (!form) return;

            // 일반 입력창 비우기
            const inputs = form.querySelectorAll('input:not([type="checkbox"]):not([type="radio"])');
            inputs.forEach(input => input.value = '');

            // 셀렉트 박스 첫 번째 옵션(전체)으로 변경
            const selects = form.querySelectorAll('select');
            selects.forEach(select => select.selectedIndex = 0);

            // Litepicker 달력이 페이지에 선언되어 있다면 선택 해제
            if (window.dateRangePicker && typeof window.dateRangePicker.clearSelection === 'function') {
                window.dateRangePicker.clearSelection();
            }

            console.log("검색 필드 초기화 완료 자동 조회를 방지")
        });
    }
});

/**
 * [전역 유틸리티 함수]
 * @function setCurrentTime
 * @description 지정된 input 요소에 현재 날짜와 시간(YYYY-MM-DD HH:mm)을 자동으로 입력함
 * @param {string} elementId - 값을 채울 input 태그의 ID
 */
function setCurrentTime(elementId) {
    const now = new Date();
    const year = now.getFullYear();
    const month = String(now.getMonth() + 1).padStart(2, '0');
    const day = String(now.getDate()).padStart(2, '0');
    const hours = String(now.getHours()).padStart(2, '0');
    const minutes = String(now.getMinutes()).padStart(2, '0');
    const seconds = String(now.getSeconds()).padStart(2, '0');

    const formattedTime = `${year}-${month}-${day} ${hours}:${minutes}:${seconds}`;
    
    // 타겟 요소가 있는지 확인하고 값을 넣음
    const target = document.getElementById(elementId);
    if (target) {
        target.value = formattedTime;
        console.log(elementId + "에 시간 입력 완료: " + formattedTime);
    } else {
        console.error(elementId + " 아이디를 찾을 수 없습니다.");
    }
}



/**
 * [파일 내보내기] 필터링된 조건 유지하여 지정된 형식으로 데이터 내보내기
 * @param {string} baseUrl = 서버의 export URL
 * @param {string} fileType - 'csv' 또는 'txt'
 */
function exportData(baseUrl, fileType) {
    console.log("내보내기 실행:", fileType);
    
    try {
        if (!baseUrl.endsWith('/')) baseUrl += '/';
        const urlParams = new URLSearchParams(window.location.search);
        urlParams.set('format', fileType);

        const checkedBoxes = document.querySelectorAll('.row-check:checked');
        if (checkedBoxes.length > 0) {
            const selectedIDs = Array.from(checkedBoxes).map(cb => cb.value);
            urlParams.set('selected_ids', selectedIDs.join(','));
        } else {
            // 선택 없으면 파라미터 자체를 삭제 (전체 내보내기 모드)
            urlParams.delete('selected_ids');
        }

        const separator = baseUrl.includes('?') ? '&' : '?';
        const fullUrl = baseUrl + separator + urlParams.toString();
        
        console.log("전송 URL:", fullUrl);
        window.location.href = fullUrl;
    } catch (e) {
        console.error("내보내기 중 오류 발생:", e);
    }
}

/**
 * csrftoken을 html안에서 하드코딩 하고 있음. 추후에 js를 별도로 분리하는 경우 해당 하뭇 사용
 * 브라우저 쿠키에서 토큰 꺼내쓰는 방식을 써야 {{csrf_token}} 문법을 장고가 해석 가능 (아니면 403에러)
 * 사용시 : csrfInput.value = getCookie('csrftoken');
 * @param {'csrftoken'} name 
 * @returns 
 */
function getCookie(name) {
    let cookieValue = null;
    if (document.cookie && document.cookie !== '') {
        const cookies = document.cookie.split(';');
        for (let i = 0; i < cookies.length; i++) {
            const cookie = cookies[i].trim();
            if (cookie.substring(0, name.length + 1) === (name + '=')) {
                cookieValue = decodeURIComponent(cookie.substring(name.length + 1));
                break;
            }
        }
    }
    return cookieValue;
}
