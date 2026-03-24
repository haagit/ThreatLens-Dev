from django import template

register = template.Library()

@register.simple_tag
def query_transform(request, **kwargs):
    """
    기존 GET 파라미터(검색 조건)를 유지하면서 
    특정 파라미터(예: page)만 변경하거나 추가
    """
    updated = request.GET.copy()  # 기존 검색 조건 복사
    
    for key, value in kwargs.items():
        if value is not None:
            updated[key] = value  # 새로운 값(페이지 번호 등)으로 덮어쓰기
        else:
            updated.pop(key, None) # 값이 없으면 삭제
            
    return updated.urlencode() # 주소창에 쓸 수 있는 문자열로 변환