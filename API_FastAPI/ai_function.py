import numpy as np
import pandas as pd
import joblib
from sklearn.pipeline import Pipeline
import threading
from sklearn.feature_extraction.text import TfidfVectorizer
from sklearn.linear_model import LogisticRegression

DOMAIN_LABEL = "domain"
model: Pipeline = None
vectorizer: TfidfVectorizer = None
ai_model_lock = threading.Lock()

class TrainManager:

    def __init__(self, max_iter=1000, threshold=0.5):
        self.model = LogisticRegression(max_iter=max_iter, class_weight="balanced")
        self.threshold = threshold

    def train(self, X, labels):
        self.model.fit(X, labels)
        return self.model

    def predict(self, X):
        probs = self.model.predict_proba(X)
        return (probs[:,1] >= self.threshold).astype(int)
    
    def predict_proba(self, X):
        return self.model.predict_proba(X)

    def set_threshold(self, threshold):
        self.threshold = threshold

manager: TrainManager = None

def load_model(file_path: str, pipeline_name: str, vectorizer_name: str, threshold: float) -> bool :
    global model, manager, vectorizer
    try :
        with ai_model_lock :
            model = joblib.load(file_path + pipeline_name)
            manager = TrainManager(threshold=threshold)
            manager.model = model
            vectorizer = joblib.load(file_path + vectorizer_name)
            return True
    except :
        return False

def predict_domain(domain: str) :
    if manager is None or vectorizer is None:
        raise Exception("모델 또는 벡터라이즈가 아직 로드되지 않음")
    
    X_new = None

    with ai_model_lock :
        X_new = vectorizer.transform([domain])
        probabilities = manager.predict_proba(X_new)
        scores = [round(p[1], 2) for p in probabilities]
        return scores
    
def set_threshold(num: float) :
    if manager is None :
        return False

    manager.set_threshold(num)
    return True