import numpy as np
from fastapi import FastAPI
from pydantic import BaseModel
import ai_function
from contextlib import asynccontextmanager

threshold: float = 0.85
version: str = "v0.0.2"

@asynccontextmanager
async def lifespan(app: FastAPI):
    # 서버 시작 시 (Startup)
    if ai_function.load_model("./models/", f"model_{version}.pkl", f"vectorizer_{version}.pkl", threshold) == False :
        print("ai model load failed")
        return
    print("server running")
    yield
    # 서버 종료 시 (Shutdown)
    print("server close")

app = FastAPI(lifespan=lifespan)

@app.get("/")
def root() :
    return {"message" : "FastAPI is running"}

@app.get("/set-threshold")
def set_threshold(num: float) :
    global threshold
    if not (0.0 <= num <= 1.0) :
        return {"message": "Invalid threshold"}
    try:
        if ai_function.set_threshold(num) == False :
            return {"message": "set-threshold failed"}
        
        threshold = num
        return {"message":f"setting threshold {num}"}
    except Exception as error:
        return {"message": f"Error: {str(error)}"}
    
@app.get("/set-version")
def set_version(ver: str) :
    global version
    if ai_function.load_model("./models/", f"model_{ver}.pkl", f"vectorizer_{ver}.pkl", threshold) == False :
        return {"message":"ai model load failed"}
    
    version = ver
    return {"message": f"모델 버전이 {version}(으)로 교체되었습니다."}


@app.get("/get-threshold")
def get_threshold() :
    return {"ai_threshold":threshold}

@app.get("/get-version")
def get_version() :
    return {"version":version}

class PredictRequests(BaseModel) :
    domain: str

@app.post("/predict")
def predict(req: PredictRequests) :

    score_result = ai_function.predict_domain(req.domain)

    score = score_result[0] if isinstance(score_result, (list, tuple, np.ndarray)) else score_result

    if isinstance(score, list) :
        score = score[0]

    pred = 1
    if score >= threshold :
        pred = 3
    elif score >= threshold * 0.8 :
        pred = 2

    return {
        "score": float(score),     # 예상 스코어
        "version": str(version),         # AI 모델 버전
        "threshold": float(threshold),     # 차단 임계값
        "pred": int(pred)                # 결과
    }

if __name__ == "__main__":
    import uvicorn
    #uvicorn.run("api:app", host="0.0.0.0", port=8080, reload=True)
    uvicorn.run("api:app",
                host="0.0.0.0",
                port=8080,
                log_level="warning",
                reload=False)