from django.urls import path
from . import views

app_name = 'dashboard'

urlpatterns = [
    path("", views.DashboardView.as_view(), name="main"),
    path("api/period-stats/", views.get_period_packet, name="api_period_stats"),
    path("api/real-time-trend-stats/", views.get_real_time_trend, name="api_real_time_trend_stats"),
    path("api/detection-status-by-policy/", views.get_detection_status_by_policy, name="api_detection_status_by_policy"),
    path("api/dashboard-logs/", views.get_dashboard_logs, name="api_dashboard_logs"),
    path("api/server-status/", views.get_server_status, name="api_server_status"),
    path("api/top-ips-data/", views.get_top_ips_data, name="api_top_ips_data"),
    path("api/summary-stats/", views.get_dashboard_summary, name="api_summary_stats"),

]