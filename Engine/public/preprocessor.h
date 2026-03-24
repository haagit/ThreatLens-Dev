#pragma once

#include "engine_define.h" // ether.h,tcp.h,ip,h 등

int parse_packet_header(CapturedPacket* pkt, PacketHeaders* out_hdrs);

int get_domain(PacketHeaders* hdrs, ParseMeta* meta);

int is_http_request(PacketHeaders* hdrs, ParseMeta* meta);

int fill_basic_info(PacketHeaders* hdrs, ParseMeta* meta);

//void fill_basic_info(const PacketHeaders* hdrs, InternalMeta* out_meta);

/* 바이너리 데이터를 문자열 데이터로 변환 저장*/
//int convert_to_parse_meta(const InternalMeta* internal , ParseMeta* parse);