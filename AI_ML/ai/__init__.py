import sys, os
sys.path.append(os.path.dirname(__file__))

from .data_preprocessor import preprocess_domains
from .ai_train_manager import TrainManager
from .evaluator import evaluate_model