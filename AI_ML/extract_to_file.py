
import joblib

PATH_FAST_API_PKL = "../Omni-layer-Hybrid-Analysis-fastapi/models/"

def save_model(model, path = PATH_FAST_API_PKL + "model_v0.0.2.pkl" ) :
    joblib.dump(model, path)
 
def save_vectorizer(vectorizer, path = PATH_FAST_API_PKL + "vectorizer_v0.0.2.pkl" ):
    joblib.dump(vectorizer, path)

def save_report(report, path="report.txt"):
    with open(path, "w") as f:
        f.write(report)

def load_model(path="model.pkl"):
    return joblib.load(path)

def load_vectorizer(path="vectorizer.pkl"):
    return joblib.load(path)

def load_report(path="report.txt"):
    with open(path, "r") as f:
        return f.read()
