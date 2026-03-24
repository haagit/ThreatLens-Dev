from django.db import models

# Create your models here.

class PacketDetectionLogs(models.Model):
    log_id = models.BigAutoField(primary_key=True)  # AUTO_INCREMENT
    detected_at = models.DateTimeField(auto_now_add=True) # 탐지 시간
    src_ip = models.GenericIPAddressField() # 출발지 IP
    dst_ip = models.GenericIPAddressField() # 목적지 IP
    src_port = models.IntegerField()        # 출발지 PORT
    dst_port = models.IntegerField()        # 목적지 PORT
    protocol = models.SmallIntegerField()   # 프로토콜 (TINYINT 대용)
    ttl = models.PositiveSmallIntegerField() # TTL
    matched_type = models.SmallIntegerField() # 1: 화이트, 2: 블랙, 3: AI
    policy_id = models.CharField(max_length=12, null=True, blank=True)
    action_taken = models.SmallIntegerField() # 1: 안전, 2: 경고, 3: 차단
    ai_version = models.CharField(max_length=20, null=True, blank=True)
    ai_score = models.DecimalField(max_digits=3, decimal_places=2, null=True, blank=True)
    threshold = models.DecimalField(max_digits=3, decimal_places=2, null=True, blank=True)
    domain = models.CharField(max_length=512)
    request_url = models.TextField()
    src_mac = models.CharField(max_length=17)
    dst_mac = models.CharField(max_length=17)
    description = models.TextField(null=True, blank=True)

    class Meta:
        managed = False
        db_table = 'packet_detection_logs'
        indexes = [
            models.Index(fields=['detected_at'], name='idx_detected_at'),
            models.Index(fields=['matched_type'], name='idx_matched_type'),
            models.Index(fields=['domain'], name='idx_domain'),
        ]