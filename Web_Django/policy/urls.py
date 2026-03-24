from django.urls import path
from .views import policy_main_views, whitelist_views, blacklist_views, timezonelist_views
app_name = 'policy'

urlpatterns = [
    path('', policy_main_views.policy_index, name='index'),
    path('detail/<str:policy_id>/', policy_main_views.policy_detail, name='policy_detail'),
    
    # --- 화이트리스트 관련 ---
    path('whitelist/', whitelist_views.whitelist_view, name='whitelist'),
    path('whitelist/export/', whitelist_views.whitelist_export, name='whitelist_export'),
    path('whitelist/check-duplicate/', whitelist_views.check_domain_duplicate, name='check_duplicate'),
    
    # --- 블랙리스트 관련  ---
    # 1. 메인 리스트 및 등록/수정/삭제 처리 (GET/POST)
    path('blacklist/', blacklist_views.blacklist_view, name='blacklist'),
    path('blacklist/check-target/', blacklist_views.check_blacklist_domain_duplicate, name='check_domain_duplicate'),
    path('blacklist/export/', blacklist_views.blacklist_export, name='blacklist_export'),
    
    # --- 타임존 정책 관련 ---
    path('timezonelist/', timezonelist_views.time_list_view, name='access_time_list'), # redirect 명칭과 일치시킴
    path('timezonelist/export/', timezonelist_views.time_export, name='access_time_export'), # export 버튼용
    

]