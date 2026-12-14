#pragma once
#include <cstdio>
#define ESP_UTILS_LOGD(...) ((void)0)
#define ESP_UTILS_LOGW(...) ((void)0)
#define ESP_UTILS_LOGE(...) std::fprintf(stderr, __VA_ARGS__)
#define ESP_UTILS_CHECK_FALSE_RETURN(v,r,...) do { if(!(v)) {std::fprintf(stderr,"Check failed: %s:%d\n",__FILE__,__LINE__);return r;} } while(0)
#define ESP_UTILS_CHECK_NULL_RETURN(v,r,...) ESP_UTILS_CHECK_FALSE_RETURN(v,r,__VA_ARGS__)
#define ESP_UTILS_CHECK_VALUE_RETURN(v,a,b,r,...) ESP_UTILS_CHECK_FALSE_RETURN((v)>=(a)&&(v)<=(b),r,__VA_ARGS__)
#define ESP_UTILS_CHECK_FALSE_GOTO(v,label,...) do { if(!(v)) goto label; } while(0)
#define ESP_UTILS_CHECK_FALSE_EXIT(v,...) do { if(!(v)) return; } while(0)
#define ESP_UTILS_CHECK_NULL_EXIT(v,...) ESP_UTILS_CHECK_FALSE_EXIT(v,__VA_ARGS__)
