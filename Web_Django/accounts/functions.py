import pyotp
import qrcode
import io
import base64

def get_otp_data(user, secret) -> str :
    if not secret :
        return ""
    # 1. OTP 주소 생성 (구글 앱 인식용)
    totp = pyotp.TOTP(secret)
    uri = totp.provisioning_uri(name=user, issuer_name="ThreatLens OTP")

    # 2. QR 코드 이미지 생성
    img = qrcode.make(uri)
    buf = io.BytesIO()
    img.save(buf)
   # HTML <img> 태그의 src에 바로 넣을 수 있는 형태
    return base64.b64encode(buf.getvalue()).decode()

def verify_otp_token(secret: str, user_input: str) -> bool :
    return pyotp.TOTP(secret).verify(user_input, valid_window=1) # True / False 반환