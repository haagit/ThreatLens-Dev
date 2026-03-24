
from db_connector import load_blacklist, load_whitelist
from ai import preprocess_domains
from ai import TrainManager
from ai import evaluate_model
from extract_to_file import save_model, save_vectorizer, save_report

# ------------------------------------------------ #
# scikit-learn 설치                                #
#                                                  #
# pip install scikit-learn                         #
# ------------------------------------------------ #
# 아래 라이브러리는 scikit-learn 설치시 추가 설치됨. #
# ------------------------------------------------ #
# joblib-1.5.3
# numpy-2.4.3
# scikit-learn-1.8.0
# scipy-1.17.1
# threadpoolctl-3.6.0
# ------------------------------------------------ #

def main():

    # 1. 데이터 로드
    bad = load_blacklist()
    good = load_whitelist()

    # 2. 데이터 전처리
    X, labels, vectorizer = preprocess_domains(bad, good)

    # 3. 학습
    manager = TrainManager()
    model = manager.train(X, labels)

    # 4. 평가
    report = evaluate_model(model, X, labels)
    print(report)

    # 5. 결과 저장
    save_model(model)
    save_vectorizer(vectorizer)
    save_report(report)

if __name__ == "__main__":
    main()

# python app.py v0.0.1                                      
#               precision    recall  f1-score   support

#            0       0.94      0.98      0.96   1000000
#            1       0.91      0.72      0.80    236364

#     accuracy                           0.93   1236364
#    macro avg       0.93      0.85      0.88   1236364
# weighted avg       0.93      0.93      0.93   1236364

# python app.py v0.0.2
#               precision    recall  f1-score   support

#            0       0.97      0.94      0.96   1000000
#            1       0.78      0.88      0.83    236364

#     accuracy                           0.93   1236364
#    macro avg       0.88      0.91      0.89   1236364
# weighted avg       0.93      0.93      0.93   1236364

# ------------------------------------------------- #
# 테스트 하는 법                                     #
#   아래의 코드를 파일로 만들어 학습 디텍터리 안에서... #
#   " trainer]$ python C:/study/teamProject/ThreatLens_26_03_16/Ai/trainer/predictor.py madang.pe.kr nudeblondeteen.com shemaletrannyporn.com"
#   와 같이 실행 해볼수 있다.                        #
#   ( 파일이름이 predictor.py인 경우의 예) 이다. )   #
#   ( 경로를 리눅스 경로로 하면 될 것~ )             #
# ------------------------------------------------ #

# import sys
# import joblib
# from ai import TrainManager
# from extract_to_file import PATH_FAST_API_PKL

# def predict_domains(domains, model_path = PATH_FAST_API_PKL + "model_v0.0.2.pkl", vectorizer_path = PATH_FAST_API_PKL + "vectorizer_v0.0.2.pkl", threshold = 0.3 ) :
#     # 저장된 모델과 벡터라이저 불러오기
#     model = joblib.load(model_path)
#     vectorizer = joblib.load(vectorizer_path)

#     # TrainManager 인스턴스 생성 후 학습된 모델 주입 v0.0.1
#     # manager = TrainManager()
#     # manager.model = model  # 이미 학습된 모델을 사용

#     # TrainManager 인스턴스 생성 후 학습된 모델 주입 v0.0.2
#     manager = TrainManager(threshold=threshold)
#     manager.model = model

#     # 새로운 도메인 벡터화
#     X_new = vectorizer.transform(domains)

#     # 예측 및 확률 반환
#     predictions = manager.predict(X_new)
#     probabilities = manager.predict_proba(X_new)

#     return predictions, probabilities

# def risk_score(probabilities):
#     """악성 확률을 기반으로 위험도 점수(0~100) 계산"""
#     scores = [round(p[1]*100, 2) for p in probabilities]
#     return scores

# # v0.0.1
# # if __name__ == "__main__":
# #     # CLI 인자로 도메인 받기
# #     if len(sys.argv) < 2:
# #         print("사용법: python predictor.py domain1 domain2 ...")
# #         sys.exit(1)

# #     new_domains = sys.argv[1:]  # 첫 번째 인자부터 도메인 리스트로 받음
# #     preds, probs = predict_domains(new_domains)

# #     for domain, pred, prob in zip(new_domains, preds, probs):
# #         label = "악성" if pred == 1 else "정상"
# #         print(f"도메인: {domain}")
# #         print(f"예측 결과: {label}")
# #         print(f"예측 확률: {prob}")
# #         print("-" * 40)

# # v0.0.2
# def main():
#     if len(sys.argv) < 2:
#         print("사용법: python predictor.py domain1 domain2 ...")
#         sys.exit(1)

#     # new_domains : 도메인 이름을 n개 만큼 배열로 받음
#     new_domains = sys.argv[1:]

#     # preds : 정상, 악성 여부
#     # probs : [ 정상 확률, 악성 확률 ]
#     # scores : 위험도 점수
#     preds, probs = predict_domains(new_domains)
#     scores = risk_score(probs)

#     for domain, pred, prob, score in zip(new_domains, preds, probs, scores):
#         label = "악성" if pred == 1 else "정상"
#         print(f"도메인: {domain}")
#         print(f"예측 결과: {label}")
#         # print(f"예측 확률: {prob}")
#         print(f"정상 확률: {prob[0]:.4f} ({prob[0]*100:.2f}%)")
#         print(f"악성 확률: {prob[1]:.4f} ({prob[1]*100:.2f}%)")
#         print(f"위험도 점수: {score}/100")
#         print("-" * 40)

# if __name__ == "__main__":
#     main()

# 결과 #

# (threatLensPy) C:\study\teamProject\ThreatLens_26_03_16\Ai\trainer>python C:/study/teamProject/ThreatLens_26_03_16/Ai/trainer/predictor.py madang.pe.kr nudeblondeteen.com shemaletrannyporn.com
# 도메인: madang.pe.kr
# 예측 결과: 정상
# 정상 확률: 0.9193 (91.93%)
# 악성 확률: 0.0807 (8.07%)
# 위험도 점수: 8.07/100
# ----------------------------------------
# 도메인: nudeblondeteen.com
# 예측 결과: 악성
# 정상 확률: 0.0007 (0.07%)
# 악성 확률: 0.9993 (99.93%)
# 위험도 점수: 99.93/100
# ----------------------------------------
# 도메인: shemaletrannyporn.com
# 예측 결과: 악성
# 정상 확률: 0.0000 (0.00%)
# 악성 확률: 1.0000 (100.00%)
# 위험도 점수: 100.0/100
# ----------------------------------------