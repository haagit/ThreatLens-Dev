from django.shortcuts import render
from django.views.generic import View
from django.core.handlers.wsgi import WSGIRequest
from django.db.models import Count
from django.db.models.functions import TruncHour, TruncDay, ExtractHour
from .models import PacketDetectionLogs
from policy.models import WhiteListPolicies, BlackListPolicies
from django.http import JsonResponse
from django.utils import timezone
from datetime import timedelta
from django.core.paginator import Paginator
import psutil
import requests

# Create your views here.

class DashboardView(View) :
    template_name = "dashboard/dashboard_main.html"

    def get(self, request: WSGIRequest) :
        return render(request, self.template_name)
    
    def post(self, request: WSGIRequest) :
        return render(request, "dashboard/dashboard_main.html")
    
    
def get_real_time_trend(request: WSGIRequest) :
    period = request.GET.get("period", "24h")
    now = timezone.now()

    if period == "7d" :
        start_time = now - timedelta(days=7)
    else :
        start_time = now - timedelta(hours=24)

    stats = PacketDetectionLogs.objects.filter(
        detected_at__gte=start_time
    ).values("action_taken").annotate(count=Count("action_taken"))

    data_dict = {item["action_taken"]: item["count"] for item in stats}
    series = [data_dict.get(1, 0), data_dict.get(2, 0), data_dict.get(3, 0)]

    return JsonResponse({"series": series})

def get_period_packet(request: WSGIRequest) :
    period = request.GET.get("period", "24h")
    now = timezone.now()

    if period == '7d' :
        start_date = (now - timedelta(days=6)).replace(hour=0, minute=0, second=0, microsecond=0)
        trunc_func = TruncDay("detected_at")
        steps = 7
    else :
        start_date = (now - timedelta(hours=23)).replace(minute=0, second=0, microsecond=0)
        trunc_func = TruncHour("detected_at")
        steps = 24

    stats = PacketDetectionLogs.objects.filter(
        detected_at__gte=start_date
        ).annotate(time_group=trunc_func).values("time_group").annotate(total=Count("log_id"))

    warn_stats = PacketDetectionLogs.objects.filter(
        detected_at__gte=start_date, action_taken=2
        ).annotate(time_group=trunc_func).values("time_group").annotate(warn=Count("log_id"))
    
    blocked_stats = PacketDetectionLogs.objects.filter(
        detected_at__gte=start_date, action_taken=3).annotate(time_group=trunc_func).values("time_group").annotate(blocked=Count("log_id"))

    all_dict = {item["time_group"]: item["total"] for item in stats}
    warn_dict = {item["time_group"]: item["warn"] for item in warn_stats}
    blocked_dict = {item["time_group"]: item["blocked"] for item in blocked_stats}

    all_data = []
    warn_data = []
    blocked_data = []
    labels = []

    for i in range(steps) :
        if period == '7d' :
            current_time = (start_date + timedelta(days=i))
            label = current_time.strftime("%m-%d")
        else :
            current_time = (start_date + timedelta(hours=i))
            label = current_time.strftime("%H")
        labels.append(label)
        all_data.append(all_dict.get(current_time, 0))
        warn_data.append(warn_dict.get(current_time, 0))
        blocked_data.append(blocked_dict.get(current_time, 0))


    return JsonResponse({
        'labels': labels, 
        'series_all': all_data,
        'series_warn': warn_data,
        'series_blocked': blocked_data
    })

def get_detection_status_by_policy(request: WSGIRequest) :
    period = request.GET.get("period", "24h")
    now = timezone.now()

    if period == "7d" :
        start_time = now - timedelta(days=7)
    else :
        start_time = now - timedelta(hours=24)

    stats = PacketDetectionLogs.objects.filter(
        detected_at__gte=start_time
    ).values("matched_type").annotate(count=Count("matched_type"))

    data_dict = {item["matched_type"]: item["count"] for item in stats}
    series = [data_dict.get(1, 0), data_dict.get(2, 0), data_dict.get(3, 0)]

    return JsonResponse({"series": series})

def get_dashboard_logs(request: WSGIRequest) :
    page_num = request.GET.get("page", 1)
    all_logs = PacketDetectionLogs.objects.all().order_by("-detected_at")

    paginator = Paginator(all_logs, 10)
    page_obj = paginator.get_page(page_num)

    log_list = []

    for log in page_obj :
        log_list.append({
            "log_id": log.log_id,
            "detected_date": log.detected_at.strftime("%Y-%m-%d"),
            "detected_time": log.detected_at.strftime("%H:%M:%S"),
            "src_ip": log.src_ip,
            "dst_ip": log.dst_ip,
            "src_port": log.src_port,
            "dst_port": log.dst_port,
            "protocol": log.protocol,
            "ttl": log.ttl,
            "matched_type": log.matched_type,
            "policy_id": log.policy_id,
            "action_taken": log.action_taken,
            "ai_version": log.ai_version,
            "ai_score": log.ai_score if log.ai_score and log.ai_score > 0 else None,
            "thresshold": log.threshold,
            "domain": log.domain,
            "request_url": log.request_url,
            "src_mac": log.src_mac,
            "dst_mac": log.dst_mac,
            "description": log.description
        })

    return JsonResponse({
        "logs": log_list,
        "pagination": {
            "current_page": page_obj.number,
            "has_previous": page_obj.has_previous(),
            "has_next": page_obj.has_next(),
            "total_count": paginator.count,
            "start_index": page_obj.start_index(),
            "end_index": page_obj.end_index(),
            "page_range": list(paginator.page_range),
        }
    })

def get_server_status(request: WSGIRequest) :
    cpu = psutil.cpu_percent(interval=1)
    memory = psutil.virtual_memory()
    return JsonResponse({
        "cpu": cpu,
        "ram": memory.percent,
        "ram_info": f"{round(memory.used/(1024**3), 1)} / {round(memory.total/(1024**3), 1)} GB"
    })

def get_top_ips_data(request: WSGIRequest) :
    period = request.GET.get("period", "24h")
    now = timezone.now()

    if period == "7d" :
        start_date = now - timedelta(days=7)
    else :
        start_date = now - timedelta(hours=24)

    logs = PacketDetectionLogs.objects.filter(detected_at__gte=start_date)

    ip_counts = {}

    for src, dst in logs.values_list("src_ip", "dst_ip") :
        ip_counts[src] = ip_counts.get(src, 0) + 1
        ip_counts[dst] = ip_counts.get(dst, 0) + 1

    sorted_ips = sorted(ip_counts.items(), key=lambda x: x[1], reverse=True)[:5]

    return JsonResponse({
        "categories": [item[0] for item in sorted_ips],
        "data": [item[1] for item in sorted_ips]
    })

def get_dashboard_summary(request: WSGIRequest) :
    today_start = timezone.now().replace(hour=0, minute=0, second=0, microsecond=0)

    today_packet_count = PacketDetectionLogs.objects.filter(detected_at__gte=today_start).count()

    peak_info = PacketDetectionLogs.objects.filter(detected_at__gte=today_start)\
        .annotate(hour=ExtractHour("detected_at"))\
        .values("hour")\
        .annotate(count=Count("log_id"))\
        .order_by("-count").first()
    
    peak_hour = f"{peak_info['hour']}:00" if peak_info else "데이터 없음"

    active_white = WhiteListPolicies.objects.filter(is_apply=WhiteListPolicies.Status.ACTIVE).count()
    total_white = WhiteListPolicies.objects.count()
    white_percent = round((active_white / total_white) * 100) if total_white > 0 else 0

    active_black = BlackListPolicies.objects.filter(is_apply=BlackListPolicies.Status.ACTIVE).count()
    total_black = BlackListPolicies.objects.count()
    black_percent = round((active_black / total_black) * 100) if total_black > 0 else 0

    FASTAPI_BASE_URL = "http://192.168.1.21:8080"
    ai_version = "Unknown"
    ai_threshold = "0.0"

    try :
        v_res = requests.get(f"{FASTAPI_BASE_URL}/get-version", timeout=1)
        if v_res.status_code == 200 :
            ai_version = v_res.json().get("version", "Unknown")
        
        t_res = requests.get(f"{FASTAPI_BASE_URL}/get-threshold", timeout=1)
        if t_res.status_code == 200 :
            ai_threshold = t_res.json().get("ai_threshold", "0.0")
    except Exception as e :
        print(f"FastAPI 연결 실패: {e}")


    return JsonResponse({
        "packets": {
            "today_total":today_packet_count,
            "peak_time": peak_hour
        },
        "white": {
            "active": active_white,
            "total": total_white,
            "percent": white_percent,
        },
        "black": {
            "active": active_black,
            "total": total_black,
            "percent": black_percent,
        },
        "ai": {
            "version": ai_version,
            "threshold": ai_threshold
        }
    })

