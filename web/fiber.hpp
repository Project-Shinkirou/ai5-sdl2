#pragma once
extern Shared *ai5_web_shared;
extern "C" {
extern unsigned ai5_web_status;
void ai5_web_begin(Shared *);
void ai5_web_step(uint64_t);
void ai5_web_end(void);
}
