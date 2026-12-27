#pragma once
struct timespec { long tv_sec; long tv_nsec; }; extern "C" int clock_gettime(int, timespec*);
