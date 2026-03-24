from django.urls import path
from . import views
app_name = 'threat_logs'

urlpatterns = [
    
    path('', views.detection_log_view, name='log_index'),
    
    # 1. 로그 목록 조회
    path('logs/', views.detection_log_view, name='log_list'),
    
    # 2. 로그 상세 정보 조회 (Ajax 비동기용)
    # <int:log_id>는 뷰 함수의 인자와 이름이 같아야 합니다.
    path('logs/<int:log_id>/', views.get_log_detail, name='get_log_detail'),
    
    # 3. 로그에서 블랙리스트/화이트리스트 정책 추가
    path('logs/add-blacklist/', views.add_blacklist_from_log, name='add_blacklist'),
    path('logs/add-whitelist/', views.add_whitelist_from_log, name='add_whitelist'),
    
    # 4. 내보내기
    path('logs/export/', views.export_logs, name='export_logs'),
]