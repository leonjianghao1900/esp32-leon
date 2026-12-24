#pragma once
#include "esp_http_server.h"
#include <stdbool.h>
#include <stdint.h>
enum { V_IDLE,V_REC,V_PLAY,V_DELETE,V_SEND };
int voice_state(void);
bool voice_ready(void);
int voice_seconds(int slot);
void voice_stamp(int slot,char *out,size_t n);
bool voice_begin(int job,int slot);
void voice_stop(void);
void voice_share(bool on);
esp_err_t voice_http(httpd_req_t *r);
bool voice_failed(void);
esp_err_t tones_http(httpd_req_t *r);
