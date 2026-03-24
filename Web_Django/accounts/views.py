from django.shortcuts import render
from django.core.handlers.wsgi import WSGIRequest
from django.http import HttpResponseRedirect, JsonResponse
from django.contrib.auth import login, logout
from django.shortcuts import redirect
from django.urls import reverse
from django.contrib.auth.views import LoginView
from django.contrib.auth.models import User
from .models import UserProfile
import sys, os
sys.path.append(os.path.dirname(__file__))
import functions
import json

# Create your views here.

class MyLoginView(LoginView) :
    template_name = 'accounts/login.html'

    # ID/PW 가 일치하면 호출됨
    def form_valid(self, form):
        user = form.get_user()
        profile, created = UserProfile.objects.get_or_create(user=user)

        self.request.session['pre_otp_user_id'] = user.id

        if not profile.is_otp_verified:
            qr_base64 = functions.get_otp_data(user.username, profile.otp_secret)

        # 처음 등록하는 경우에만 QR 이미지를 보냄
            return JsonResponse({
                "status": "require_otp",
                "qr_image": qr_base64,
                "is_first_time": True
            })
        else:
        # 이미 등록된 경우 숫자 입력창만 띄우게 함 (QR 이미지 안 보냄)
            return JsonResponse({
                "status": "require_otp",
                "is_first_time": False
            })

    
    # ID/PW 가 불일치 할 때 호출됨
    def form_invalid(self, form):
        return JsonResponse({
            "status":"error",
            "message":"아이디 또는 비밀번호가 올바르지 않습니다."
        }, status=400)

def otp_verify(request: WSGIRequest) :
    if request.method != "POST" :
        return JsonResponse({"status":"fail"}, status=400)
    
    token = request.POST.get('token')

    if not token :
        return JsonResponse({"status":"fail", "message":"No token provided"}, status=400)

    user_id = request.session.get('pre_otp_user_id')

    if not user_id :
        return JsonResponse({"status":"fail", "message": "Session expired"}, status=400)

    try :
        user = User.objects.get(id=user_id)
        if functions.verify_otp_token(user.userprofile.otp_secret, token) :
            if not user.userprofile.is_otp_verified :
                user.userprofile.is_otp_verified = True
                user.userprofile.save()
            login(request, user)
            del request.session['pre_otp_user_id']
            return JsonResponse({"status": "success"})
        else :
            return JsonResponse({"status": "fail", "message":"토큰 번호가 일치하지 않음."}, status=400)

    except User.DoesNotExist :
        print("유저 없음")
        return JsonResponse({"status":"fail", "message":"User not fount"}, status=400)

    return JsonResponse({"status":"fail"}, status=400)


def logout_view(request: WSGIRequest) -> HttpResponseRedirect :
    logout(request)
    return redirect(reverse('login'))