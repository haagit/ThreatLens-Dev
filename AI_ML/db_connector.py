
def load_blacklist(path="datas/unique_blacklist_adult_shadow.txt"):
    with open(path) as f:
        return [x.strip() for x in f]

def load_whitelist(path="datas/unique_good_domains.txt"):
    with open(path) as f:
        return [x.strip() for x in f]
