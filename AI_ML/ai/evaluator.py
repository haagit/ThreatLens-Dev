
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

from sklearn.metrics import classification_report

def evaluate_model(model, X, labels):
    """모델 성능 평가 (Accuracy, F1 등)"""
    predictions = model.predict(X)
    report = classification_report(labels, predictions)
    return report