🛡️ ThreatLens: AI-Powered Web Access Control Solution
네트워크 트래픽 실시간 분석 및 AI 기반 위협 탐지 통합 보안 플랫폼

📝 Project Overview
본 프로젝트는 L4/L7 패킷 분석 엔진과 AI 모델, 그리고 이를 통합 관리하는 웹 플랫폼으로 구성된 엔드 투 엔드 보안 솔루션입니다. 네트워크 말단에서의 실시간 탐지와 관리자의 편의성을 동시에 확보하는 것을 목표로 합니다.

🏗️ System Architecture
프로젝트는 크게 4개의 핵심 모듈로 구성되어 유기적으로 동작합니다.

Engine (C): Raw Socket 및 libpcap 기반 고속 패킷 캡처 및 세션 제어 엔진.

AI_ML (Python): 탐지된 트래픽의 위험도를 분석하고 교차 검증하는 기계학습 모델.

Web_Django (Python): 보안 정책 설정, 실시간 로그 모니터링 및 시각화 대시보드.

API_FastAPI (Python): 엔진과 웹 서버 간의 실시간 이벤트 동기화 및 데이터 파이프라인.

🚀 Key Achievements (개인 기여 및 디벨롭)
1. 네트워크 최적화 및 안정성 강화 (C)
인터페이스 분리: tcpdump 분석을 통해 eno1/3/4 인터페이스 구조를 파악하고 소켓 바인딩을 재설계하여 패킷 유실 문제 해결.

메모리 무결성: Valgrind를 활용하여 초기화 단계의 메모리 누수 지점을 제거하고 무결점 메모리 관리 달성.

2. 실시간 정책 동기화 아키텍처 (FastAPI & Django)
이벤트 구동형 설계: 무의미한 DB 폴링을 제거하기 위해 트리거 파일 기반의 이벤트 루프 구현, 시스템 부하 최소화 및 실시간성 확보.

모듈화 개발: 프론트엔드 JS 기능 모듈화를 통해 코드 재사용성과 유지보수성 향상.

3. 지속적인 보안 및 품질 관리 (DevSecOps)
Snyk Integration: 오픈소스 라이브러리 및 소스코드 보안 취약점(SAST) 상시 모니터링 도입.

AI-Assisted Development: Cursor 및 GitHub Copilot을 활용한 코드 리팩토링 및 성능 최적화 진행.

🛠 Tech Stack
Languages: C, Python 3.10+, Shell Script, JavaScript

Frameworks: Django, FastAPI

Database: MariaDB, Redis (for caching)

Tools: Linux (CentOS/Ubuntu), Git, Valgrind, Snyk

📂 Directory Structure
.
├── Engine/          # C 기반 패킷 분석 및 제어 엔진
├── AI_ML/           # AI 위협 분석 모델 및 스크립트
├── Web_Django/      # 통합 관리 대시보드 및 사용자 인터페이스
└── API_FastAPI/     # 실시간 데이터 통신 및 API 서버
