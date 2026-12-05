/* Minimal stand-ins for STM32 HAL types/macros referenced by the firmware
 * sound-engine headers. None of this touches hardware. GPL-3.0-only. */
#ifndef HOST_HAL_H
#define HOST_HAL_H
#include <stdint.h>

#if !defined(__clang__) || !(defined(__arm__) || defined(__aarch64__) || defined(__x86_64__))
#ifndef __fp16
#define __fp16 _Float16
#endif
#endif

typedef enum { HAL_OK = 0, HAL_ERROR, HAL_BUSY, HAL_TIMEOUT } HAL_StatusTypeDef;
typedef enum { RESET = 0, SET = 1 } FlagStatus, ITStatus;
typedef enum { GPIO_PIN_RESET = 0, GPIO_PIN_SET } GPIO_PinState;

typedef struct { volatile uint32_t IDR, ODR, BSRR; } GPIO_TypeDef;
/* Port B/D input bits are the output-jack detect switches the mixer reads;
 * the host sets them to say which plugin outputs are active. */
extern GPIO_TypeDef host_gpio[5];
#define GPIOA (&host_gpio[0])
#define GPIOB (&host_gpio[1])
#define GPIOC (&host_gpio[2])
#define GPIOD (&host_gpio[3])
#define GPIOE (&host_gpio[4])
#define GPIO_PIN_0 0x0001u
#define GPIO_PIN_1 0x0002u
#define GPIO_PIN_2 0x0004u
#define GPIO_PIN_3 0x0008u
#define GPIO_PIN_4 0x0010u
#define GPIO_PIN_5 0x0020u
#define GPIO_PIN_6 0x0040u
#define GPIO_PIN_7 0x0080u
#define GPIO_PIN_8 0x0100u
#define GPIO_PIN_9 0x0200u
#define GPIO_PIN_10 0x0400u
#define GPIO_PIN_11 0x0800u
#define GPIO_PIN_12 0x1000u
#define GPIO_PIN_13 0x2000u
#define GPIO_PIN_14 0x4000u
#define GPIO_PIN_15 0x8000u

typedef struct { int dummy; } I2S_HandleTypeDef;
typedef struct { int dummy; } UART_HandleTypeDef;
typedef struct { int dummy; } TIM_HandleTypeDef;
typedef struct { int dummy; } SPI_HandleTypeDef;
typedef struct { int dummy; } DMA_HandleTypeDef;
typedef struct { int dummy; } ADC_HandleTypeDef;
typedef struct { int dummy; } RNG_HandleTypeDef;
typedef struct { int dummy; } CRC_HandleTypeDef;
typedef struct { int dummy; } SD_HandleTypeDef;

#define I2S_AUDIOFREQ_44K 44100u
#define I2S_AUDIOFREQ_48K 48000u
#define EXTI4_IRQn 0
#define EXTI9_5_IRQn 0
#define TIM_IT_UPDATE 0
#define __HAL_TIM_DISABLE_IT(h,i) do{}while(0)
#define __HAL_TIM_ENABLE_IT(h,i) do{}while(0)
#define __HAL_TIM_SetCounter(h,v) do{}while(0)

typedef struct { volatile uint32_t FPDSCR; } FPU_Type;
extern FPU_Type host_fpu;
#define FPU (&host_fpu)
#define FPU_FPDSCR_FZ_Msk (1u<<24)

typedef struct { volatile uint32_t CYCCNT; } DWT_Type;
extern DWT_Type host_dwt;
#define DWT (&host_dwt)
uint32_t HAL_RCC_GetHCLKFreq(void);
void HAL_Delay(uint32_t ms);

#define assert_param(x) ((void)0)
#ifndef UNUSED
#define UNUSED(x) ((void)(x))
#endif
uint32_t HAL_GetTick(void);
uint32_t HAL_RNG_GetRandomNumber(RNG_HandleTypeDef *h);
#endif
