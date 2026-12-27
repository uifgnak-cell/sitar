#pragma once
extern "C" { float sinf(float); float cosf(float); float expf(float); float powf(float, float); float log10f(float); float tanhf(float); float atan2f(float, float);
double sin(double); double cos(double); double pow(double, double); double fmod(double, double); double acos(double); double exp(double); }
#define sqrtf __builtin_sqrtf
#define fabsf __builtin_fabsf
#define floorf __builtin_floorf
#define ceilf __builtin_ceilf
#define sqrt __builtin_sqrt
#define fabs __builtin_fabs
#define floor __builtin_floor
#define ceil __builtin_ceil
