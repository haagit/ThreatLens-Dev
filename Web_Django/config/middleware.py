from django.shortcuts import redirect
from django.urls import reverse
from django.conf import settings
from django.core.handlers.wsgi import WSGIRequest

class LoginRequiredMiddleware :
    def __init__(self, get_response) :
        self.get_response = get_response
        self.login_url = reverse('login')
        self.logout_url = reverse('accounts:logout')
        self.otp_verify_url = reverse('accounts:otp_verify')

    def __call__(self, request: WSGIRequest) :
        # 로그인 페이지, 로그아웃 페이지, OTP 검증 페이지 등 로그인 관련 URL은 통과
        if request.path in [self.login_url, self.logout_url, self.otp_verify_url] :
            return self.get_response(request)
        
        # 인증되지 않은 사용자(미로그인)라면 로그인 페이지로 리디렉션
        if not request.user.is_authenticated :
            return redirect(self.login_url)
        
        if 'pre_otp_user_id' in request.session :
            return redirect(self.login_url)

        # 로그인된 사용자라면 다음 미들웨어 또는 뷰 처리 진행
        return self.get_response(request)
        
