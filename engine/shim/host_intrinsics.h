/* Portable C implementations of the ARM Cortex-M DSP intrinsics used by the
 * firmware. Bit-exact with the ARMv7E-M definitions. GPL-3.0-only. */
#ifndef HOST_INTRINSICS_H
#define HOST_INTRINSICS_H
#include <stdint.h>

#ifndef __STATIC_FORCEINLINE
#define __STATIC_FORCEINLINE static inline __attribute__((always_inline))
#endif
#ifndef __STATIC_INLINE
#define __STATIC_INLINE static inline
#endif

static inline int32_t host_sat(int64_t v, int64_t lo, int64_t hi){ return (int32_t)(v<lo?lo:(v>hi?hi:v)); }
static inline int32_t host_sat16(int32_t v){ return v < -32768 ? -32768 : (v > 32767 ? 32767 : v); }

#define __SSAT(ARG,SAT) host_sat((int64_t)(ARG), -(1LL<<((SAT)-1)), (1LL<<((SAT)-1))-1)
#define __USAT(ARG,SAT) host_sat((int64_t)(ARG), 0, (1LL<<(SAT))-1)

static inline uint32_t __QADD16(uint32_t a, uint32_t b){
  int32_t lo = host_sat16((int16_t)(a & 0xFFFF) + (int16_t)(b & 0xFFFF));
  int32_t hi = host_sat16((int16_t)(a >> 16) + (int16_t)(b >> 16));
  return ((uint32_t)(uint16_t)lo) | ((uint32_t)(uint16_t)hi << 16);
}
static inline uint32_t __QSUB16(uint32_t a, uint32_t b){
  int32_t lo = host_sat16((int16_t)(a & 0xFFFF) - (int16_t)(b & 0xFFFF));
  int32_t hi = host_sat16((int16_t)(a >> 16) - (int16_t)(b >> 16));
  return ((uint32_t)(uint16_t)lo) | ((uint32_t)(uint16_t)hi << 16);
}
static inline uint32_t __SADD16(uint32_t a, uint32_t b){
  int32_t lo = (int16_t)(a & 0xFFFF) + (int16_t)(b & 0xFFFF);
  int32_t hi = (int16_t)(a >> 16) + (int16_t)(b >> 16);
  return ((uint32_t)(uint16_t)lo) | ((uint32_t)(uint16_t)hi << 16);
}
static inline int32_t __QADD(int32_t a, int32_t b){ return host_sat((int64_t)a + b, INT32_MIN, INT32_MAX); }
static inline int32_t __QSUB(int32_t a, int32_t b){ return host_sat((int64_t)a - b, INT32_MIN, INT32_MAX); }
static inline uint64_t __SMLALD(uint32_t a, uint32_t b, uint64_t acc){
  int64_t r = (int64_t)acc + (int32_t)(int16_t)(a & 0xFFFF) * (int32_t)(int16_t)(b & 0xFFFF)
                           + (int32_t)(int16_t)(a >> 16) * (int32_t)(int16_t)(b >> 16);
  return (uint64_t)r;
}
#define __PKHBT(A,B,SH) ((uint32_t)( ((uint32_t)(A) & 0x0000FFFFUL) | (((uint32_t)(B) << (SH)) & 0xFFFF0000UL) ))
#define __PKHTB(A,B,SH) ((uint32_t)( ((uint32_t)(A) & 0xFFFF0000UL) | (((uint32_t)(B) >> (SH)) & 0x0000FFFFUL) ))
static inline uint8_t __CLZ(uint32_t v){ return v ? (uint8_t)__builtin_clz(v) : 32; }
#define __NOP() do{}while(0)
#define __DSB() do{}while(0)
#define __ISB() do{}while(0)
#define __disable_irq() do{}while(0)
#define __enable_irq() do{}while(0)
#endif
