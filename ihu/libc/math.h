#pragma once
#define HUGE_VAL (1.0 / 0.0)
#define HUGE_VALF (1.0f / 0.0f)
#define INFINITY HUGE_VALF
#define NAN (0.0f / 0.0f)
double fabs(double v);
double sqrt(double v);
double floor(double v);
double ceil(double v);
double sin(double v);
double cos(double v);
double atan(double v);
double exp(double v);
double log(double v);
double pow(double base, double e);
float fabsf(float v);
float sqrtf(float v);
float sinf(float v);
float cosf(float v);
