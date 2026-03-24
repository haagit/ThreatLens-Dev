# CC = gcc
# CFLAGS = -g -pg -Wall -I ./public -std=gnu11
# LDLIBS = -lpcap -lpthread 

# TARGET = main
# SRCS = $(wildcard ./private/*.c)
# OBJS = $(SRCS:.c=.o)

# $(TARGET) : $(OBJS)
# 	$(CC) $(CFLAGS) -o $@ $^ $(LDLIBS)
# 	rm -f $(OBJS)

# %.o: %.c
# 	$(CC) $(CFLAGS) -c $< -o $@

# .PHONY: clean
# clean :
# 	rm -f $(TARGET)

CC = gcc
CFLAGS = -g -pg -Wall -I./public -I./public/tables_db -I/usr/include/mysql -std=gnu11
LDFLAGS = -L/usr/lib64/mysql
LDLIBS = -lpcap -lpthread -lcurl -lcjson -lmysqlclient

TARGET = main

# 폴더 설정
SRC_DIR = ./private
OBJ_DIR = ./obj

# # 소스 및 오브젝트 경로 설정
# SRCS = $(wildcard $(SRC_DIR)/*.c)
# # ./private/a.c -> ./obj/a.o 형태로 변환
# OBJS = $(patsubst $(SRC_DIR)/%.c, $(OBJ_DIR)/%.o, $(SRCS))

# 소스 및 오브젝트 경로 설정 (하위 디렉터리까지 포함)
SRCS = $(shell find $(SRC_DIR) -name '*.c')
OBJS = $(patsubst $(SRC_DIR)/%.c, $(OBJ_DIR)/%.o, $(SRCS))

# 최종 타겟 빌드
$(TARGET) : $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS) $(LDLIBS)

# # 개별 소스 파일 컴파일 (오브젝트 폴더가 없으면 생성 후 컴파일)
# $(OBJ_DIR)/%.o: $(SRC_DIR)/%.c
# 	@mkdir -p $(OBJ_DIR)
# 	$(CC) $(CFLAGS) -c $< -o $@

# obj/ 내부에 private/와 동일한 디렉터리 구조 생성
$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

# 정리 규칙 (오브젝트 폴더까지 통째로 삭제)
.PHONY: clean
clean :
	rm -f $(TARGET)
	rm -rf $(OBJ_DIR)