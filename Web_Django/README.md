프로젝트 처음 pull 받으신 후에는 반드시 가상환경을 켜고 아래 명령어를 입력해 주세요


** 데이터 베이스 초기화 **

settings.py 내 DATABASES 설정과 동일한 이름의 데이터베이스 생성 후 진행
(threatlens 로 만드시면 됩니다)

현재 db.sql 파일에서 정의된 바 기준으로 policy/models.py에서 모든 테이블 만들어져 있습니다.
시퀀스 생성 로직은 각 테이블 클래스 안에서 db에 설정된 시퀀스를 호출하는 save()메서드 로직 추가 필요합니다.

migrate하시면 각자 vm 리눅스 안에 테이블이 생성됩니다. 데이터는 공유되지 않습니다.
```bash 
python manage.py migrate -> vm에 db랑 테이블 없는 경우
 ```

runserver 실행 전 migrate 실행하라는 안내 이후 이미 있는 테이블이라는 충돌 생기는 경우
```bash
python manage.py migrate policy --fake
```

** 각 앱의 models.py를 필드 추가, 속성 변경 등 테이블 구조 수정 하는 경우
```bash
python manage.py makemigrations 
``` 
-> 새 파일 생성 확인

** git push할때 해당 앱/migrations폴더 내 ** 모든 파일 ** 추가(add).

** git pull 받고나서 수정된 db를 반영하기 위헤 필수.
```bash 
python manage.py migrate
``` 




** 로그 폴더가 없어서 에러가 날 경우 **
```bash
mkdir logs
```

** UI 및 디자인 가이드 **
- 우리 프로젝트는 **Tabler** 테마를 사용합니다.
- UI 컴포넌트는 
- [Tabler Demo](https://tabler.io/demo)에서 브라우저 개발자 도구를 활용해 필요한 코드를 복사해서 가져다 쓰세요.
- 예 : 원하는 아이콘 클릭 class 이름 확인 방패 아이콘 ```<i class='ti ti-shield'></i>``` 사용 

- [Tabler Docs](https://docs.tabler.io/)에서 원하는 ui를 확인하고 정확한 코드쓰는 방법을 제공합니다.
- 아이콘은 `base.html`에 포함된 **Tabler Icons** (`ti ti-이름`)를 사용합니다.

** common.js 가이드 **
- 사용가능 기능, 사용법 주석 명시하였으며 whitelist.html 스크립트 블럭 참고하시면 됩니다.

** 페이지네이션 가이드 **
- 공용 페이지네이션 사용시 html파일 
페이지네이션 배치 위치에
```bash
python {% include "pagination.html" %}
```

상단에 커스텀 태그즈 로드: 검색조건 유지하기 위함
```bash
python {% load custom_tags %}
```