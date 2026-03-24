import data_preprocessor
import ai_train_program
import evaluator

from sklearn.linear_model import LogisticRegression

class TrainManager:

    # v0.0.1
    # def __init__(self, max_iter=1000):
    #     self.model = LogisticRegression(max_iter=max_iter)

    # v0.0.2
    def __init__(self, max_iter=1000, threshold=0.5):
        # class_weight="balanced" → 정상/악성 데이터 불균형을 자동 보정
        self.model = LogisticRegression(max_iter=max_iter, class_weight="balanced")
        self.threshold = threshold

    def train(self, X, labels):
        self.model.fit(X, labels)
        return self.model
    
    # v0.0.1
    # def predict(self, X):
    #     return self.model.predict(X)

    # v0.0.2
    def predict(self, X):
        # 확률 기반으로 threshold 적용
        probs = self.model.predict_proba(X)
        return (probs[:,1] >= self.threshold).astype(int)
    
    def predict_proba(self, X):
        return self.model.predict_proba(X)

    # v0.0.2
    def set_threshold(self, threshold):
        """동적으로 threshold 변경 가능"""
        self.threshold = threshold
