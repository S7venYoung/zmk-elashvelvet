/* SPDX-License-Identifier: MIT */
#pragma once
#include "common/web_transfer.h"
bool velvet_web_idle(unsigned ms);
bool velvet_web_transfer_active(void);
void velvet_web_touch(void);
void velvet_web_finish(void);
void velvet_web_reply(const uint8_t *p);
int velvet_web_submit(const uint8_t *p,unsigned size);
void velvet_web_call(const uint8_t *p,unsigned size,uint8_t *out);
void velvet_web_phone_call(const uint8_t *p,unsigned size,uint8_t *out,uint32_t session);
