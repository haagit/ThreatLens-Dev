# This is an auto-generated Django model module.
# You'll have to do the following manually to clean this up:
#   * Rearrange models' order
#   * Make sure each model has one field with primary_key=True
#   * Make sure each ForeignKey and OneToOneField has `on_delete` set to the desired behavior
#   * Remove `managed = False` lines if you wish to allow Django to create, modify, and delete the table
# Feel free to rename the models, but don't rename db_table values or field names.
from django.db import models


class AccessTimePolicies(models.Model):
    time_zone_id = models.CharField(primary_key=True, max_length=8)
    time_zone_name = models.CharField(max_length=100)
    utc = models.IntegerField(default=9) # 9 만 일단 넣을것
    start_time = models.TimeField()
    end_time = models.TimeField()
    days_of_week = models.IntegerField(default=127)
    creator = models.ForeignKey('AuthUser', models.DO_NOTHING, related_name='access_time_created')
    created_at = models.DateTimeField(auto_now_add=True)
    updator = models.ForeignKey('AuthUser', models.DO_NOTHING, related_name='access_time_updated')
    updated_at = models.DateTimeField(auto_now=True)
    description = models.TextField(blank=True, null=True)

    class Meta:
        managed = False
        db_table = 'access_time_policies'


class AccountsUserprofile(models.Model):
    id = models.BigAutoField(primary_key=True)
    otp_secret = models.CharField(max_length=32)
    user = models.OneToOneField('AuthUser', models.DO_NOTHING)

    class Meta:
        managed = False
        db_table = 'accounts_userprofile'


class AdminAccessLogs(models.Model):
    id = models.BigAutoField(primary_key=True)
    login_id = models.CharField(max_length=150)
    admin_user = models.ForeignKey('AuthUser', models.DO_NOTHING, db_column='admin_user', blank=True, null=True)
    login_at = models.DateTimeField()
    ip_address = models.CharField(max_length=45)
    is_success = models.IntegerField()

    class Meta:
        managed = False
        db_table = 'admin_access_logs'


class AuthGroup(models.Model):
    name = models.CharField(unique=True, max_length=150)

    class Meta:
        managed = False
        db_table = 'auth_group'


class AuthGroupPermissions(models.Model):
    id = models.BigAutoField(primary_key=True)
    group = models.ForeignKey(AuthGroup, models.DO_NOTHING)
    permission = models.ForeignKey('AuthPermission', models.DO_NOTHING)

    class Meta:
        managed = False
        db_table = 'auth_group_permissions'
        unique_together = (('group', 'permission'),)


class AuthPermission(models.Model):
    name = models.CharField(max_length=255)
    content_type = models.ForeignKey('DjangoContentType', models.DO_NOTHING)
    codename = models.CharField(max_length=100)

    class Meta:
        managed = False
        db_table = 'auth_permission'
        unique_together = (('content_type', 'codename'),)


class AuthUser(models.Model):
    password = models.CharField(max_length=128)
    last_login = models.DateTimeField(blank=True, null=True)
    is_superuser = models.IntegerField()
    username = models.CharField(unique=True, max_length=150)
    first_name = models.CharField(max_length=150)
    last_name = models.CharField(max_length=150)
    email = models.CharField(max_length=254)
    is_staff = models.IntegerField()
    is_active = models.IntegerField()
    date_joined = models.DateTimeField()

    class Meta:
        managed = False
        db_table = 'auth_user'


class AuthUserGroups(models.Model):
    id = models.BigAutoField(primary_key=True)
    user = models.ForeignKey(AuthUser, models.DO_NOTHING)
    group = models.ForeignKey(AuthGroup, models.DO_NOTHING)

    class Meta:
        managed = False
        db_table = 'auth_user_groups'
        unique_together = (('user', 'group'),)


class AuthUserUserPermissions(models.Model):
    id = models.BigAutoField(primary_key=True)
    user = models.ForeignKey(AuthUser, models.DO_NOTHING)
    permission = models.ForeignKey(AuthPermission, models.DO_NOTHING)

    class Meta:
        managed = False
        db_table = 'auth_user_user_permissions'
        unique_together = (('user', 'permission'),)


class BlackListPolicies(models.Model):
    class Status(models.IntegerChoices):
        DELETED = -1, '삭제'
        INACTIVE = 0, '미적용'
        ACTIVE = 1, '적용'
        
    policy_id = models.CharField(primary_key=True, max_length=12) # b_00000000001 형식 DB에 트리거 생성되어있어 자동으로 들어갈것
    policy_name = models.CharField(unique=True, max_length=50)
    domain = models.CharField(unique=True, max_length=512, blank=True, null=True)
    regex_pattern = models.CharField(max_length=512, blank=True, null=True)
    is_apply = models.IntegerField(choices=Status.choices, default=Status.ACTIVE) # 0: 미적용, 1: 적용, -1: 삭제	
    is_temporary = models.IntegerField(default=1) # 0:영구 1:임시
    expired_at = models.DateTimeField(blank=True, null=True)
    time_zone = models.ForeignKey('AccessTimePolicies', models.DO_NOTHING, blank=True, null=True) # time_zone_id
    danger_level = models.IntegerField(default=1) # 1: 경고, 2: 차단	
    category = models.CharField(max_length=50)
    created_source = models.IntegerField(default=1) # 1:관리자, 2:AI
    creator = models.ForeignKey('AuthUser', models.DO_NOTHING, related_name='blacklist_created')
    created_at = models.DateTimeField(auto_now_add=True)
    updator = models.ForeignKey('AuthUser', models.DO_NOTHING, related_name='blacklist_updated')
    updated_at = models.DateTimeField(auto_now=True)
    description = models.TextField(blank=True, null=True)

    class Meta:
        managed = False
        db_table = 'black_list_policies'


class DjangoAdminLog(models.Model):
    action_time = models.DateTimeField()
    object_id = models.TextField(blank=True, null=True)
    object_repr = models.CharField(max_length=200)
    action_flag = models.PositiveSmallIntegerField()
    change_message = models.TextField()
    content_type = models.ForeignKey('DjangoContentType', models.DO_NOTHING, blank=True, null=True)
    user = models.ForeignKey(AuthUser, models.DO_NOTHING)

    class Meta:
        managed = False
        db_table = 'django_admin_log'


class DjangoContentType(models.Model):
    app_label = models.CharField(max_length=100)
    model = models.CharField(max_length=100)

    class Meta:
        managed = False
        db_table = 'django_content_type'
        unique_together = (('app_label', 'model'),)


class DjangoMigrations(models.Model):
    id = models.BigAutoField(primary_key=True)
    app = models.CharField(max_length=255)
    name = models.CharField(max_length=255)
    applied = models.DateTimeField()

    class Meta:
        managed = False
        db_table = 'django_migrations'


class DjangoSession(models.Model):
    session_key = models.CharField(primary_key=True, max_length=40)
    session_data = models.TextField()
    expire_date = models.DateTimeField()

    class Meta:
        managed = False
        db_table = 'django_session'


class PacketDetectionLogs(models.Model):
    log_id = models.BigAutoField(primary_key=True)
    detected_at = models.DateTimeField() # 예 : 2026-03-13 15:30:45.123456  (idx)
    src_ip = models.CharField(max_length=45)
    dst_ip = models.CharField(max_length=45)
    src_port = models.IntegerField()
    dst_port = models.IntegerField()
    protocol = models.IntegerField()
    ttl = models.IntegerField()
    matched_type = models.IntegerField() # '1: 화이트, 2: 블랙, 3: AI',  (idx)
    policy_id = models.CharField(max_length=12, blank=True, null=True)  # '매칭된 정책 아이디',
    action_taken = models.IntegerField()    #'1: 안전, 2: 경고, 3: 차단',
    ai_version = models.CharField(max_length=20, blank=True, null=True)
    ai_score = models.DecimalField(max_digits=3, decimal_places=2, blank=True, null=True)
    threshold = models.DecimalField(max_digits=3, decimal_places=2, blank=True, null=True)
    domain = models.CharField(max_length=512)   #(idx)
    request_url = models.TextField()  # 'URL 전체',
    src_mac = models.CharField(max_length=17)
    dst_mac = models.CharField(max_length=17)
    description = models.TextField(blank=True, null=True)

    class Meta:
        managed = False
        db_table = 'packet_detection_logs'


class WhiteListPolicies(models.Model):
    class Status(models.IntegerChoices):
        DELETED = -1, '삭제'
        INACTIVE = 0, '미적용'
        ACTIVE = 1, '적용'
    
    policy_id = models.CharField(primary_key=True, max_length=12) # 'w0000000001'
    policy_name = models.CharField(unique=True, max_length=50)
    domain = models.CharField(unique=True, max_length=512)
    is_apply = models.IntegerField(choices=Status.choices, default=Status.ACTIVE)
    creator = models.ForeignKey('AuthUser', models.DO_NOTHING, db_column='creator_id', related_name='whitelist_created')
    created_at = models.DateTimeField(auto_now_add=True)
    updator = models.ForeignKey('AuthUser', models.DO_NOTHING, db_column='updator_id', related_name='whitelist_updated')
    updated_at = models.DateTimeField(auto_now=True)
    description = models.TextField(blank=True, null=True)

    class Meta:
        managed = False
        db_table = 'white_list_policies'
