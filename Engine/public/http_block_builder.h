#pragma once
#ifndef HTTP_BLOCK_BUILDER_H
#define HTTP_BLOCK_BUILDER_H
#include "engine_define.h"

int create_socket(const char* ifname);

int send_http_block_packet(ParseMeta* meta, PacketHeaders* hdrs, int client_socket, int server_socket);

int send_to_client(ParseMeta* meta, PacketHeaders* hdrs, int client_socket);

int send_to_server(PacketHeaders* hdrs, int server_socket);

/* 3. HTTP 응답 전문(Header + HTML Body) 생성 */
int build_warning_http_payload(char* buffer, ParseMeta* meta);

int cal_sequence(PacketHeaders* hdrs);

uint16_t checksum16(const void* data, size_t len);

uint16_t tcp_checksum_strict(const struct ip* ip_h, const struct tcphdr* tcp_h, const uint8_t* payload, size_t payload_len);


#endif