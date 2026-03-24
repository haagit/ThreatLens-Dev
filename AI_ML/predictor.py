
"""
학습된 AI를 테스트해 보는 예)
"""

import sys
import joblib
from ai import TrainManager
from extract_to_file import PATH_FAST_API_PKL

def predict_domains(domains, model_path = PATH_FAST_API_PKL + "model_v0.0.2.pkl", vectorizer_path = PATH_FAST_API_PKL + "vectorizer_v0.0.2.pkl", threshold = 0.3 ) :
    # 저장된 모델과 벡터라이저 불러오기
    model = joblib.load(model_path)
    vectorizer = joblib.load(vectorizer_path)

    # TrainManager 인스턴스 생성 후 학습된 모델 주입 v0.0.1
    # manager = TrainManager()
    # manager.model = model  # 이미 학습된 모델을 사용

    # TrainManager 인스턴스 생성 후 학습된 모델 주입 v0.0.2
    manager = TrainManager(threshold=threshold)
    manager.model = model

    # 새로운 도메인 벡터화
    X_new = vectorizer.transform(domains)

    # 예측 및 확률 반환
    predictions = manager.predict(X_new)
    probabilities = manager.predict_proba(X_new)

    return predictions, probabilities

def risk_score(probabilities):
    """악성 확률을 기반으로 위험도 점수(0~100) 계산"""
    scores = [round(p[1]*100, 2) for p in probabilities]
    return scores

# v0.0.1
# if __name__ == "__main__":
#     # CLI 인자로 도메인 받기
#     if len(sys.argv) < 2:
#         print("사용법: python predictor.py domain1 domain2 ...")
#         sys.exit(1)

#     new_domains = sys.argv[1:]  # 첫 번째 인자부터 도메인 리스트로 받음
#     preds, probs = predict_domains(new_domains)

#     for domain, pred, prob in zip(new_domains, preds, probs):
#         label = "악성" if pred == 1 else "정상"
#         print(f"도메인: {domain}")
#         print(f"예측 결과: {label}")
#         print(f"예측 확률: {prob}")
#         print("-" * 40)

# v0.0.2
def main():
    if len(sys.argv) < 2:
        print("사용법: python predictor.py domain1 domain2 ...")
        sys.exit(1)

    new_domains = sys.argv[1:]
    preds, probs = predict_domains(new_domains)

    scores = risk_score(probs)

    for domain, pred, prob, score in zip(new_domains, preds, probs, scores):
        label = "악성" if pred == 1 else "정상"
        print(f"도메인: {domain}")
        print(f"예측 결과: {label}")
        print(f"예측 확률: {prob}")
        print(f"위험도 점수: {score}/100")
        print("-" * 40)

if __name__ == "__main__":
    main()