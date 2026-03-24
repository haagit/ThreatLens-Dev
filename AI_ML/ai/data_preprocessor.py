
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

from sklearn.feature_extraction.text import TfidfVectorizer

def preprocess_domains(bad, good):

    domains = bad + good
    labels = [1]*len(bad) + [0]*len(good)

    vectorizer = TfidfVectorizer(
        analyzer="char",
        ngram_range=(2,5),
        min_df=3
    )
    X = vectorizer.fit_transform(domains)
    return X, labels, vectorizer
