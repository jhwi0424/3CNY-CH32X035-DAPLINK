#ifndef DAP_RISCV_COMPILER_H
#define DAP_RISCV_COMPILER_H

#define __ASM __asm
#define __WEAK __attribute__((weak))
#define __STATIC_INLINE static inline
#define __STATIC_FORCEINLINE static inline __attribute__((always_inline))
#define __NOP() __asm volatile("nop")

#endif
