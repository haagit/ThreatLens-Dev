from django.urls import path
from . import views

app_name = 'accounts'

urlpatterns = [
    path('logout/', views.logout_view, name='logout'),
    path('otp-verify/', views.otp_verify, name='otp_verify'),
]