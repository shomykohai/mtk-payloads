CONFIG_TIMER_IMPL         ?= $(if $(filter y,$(CONFIG_TIMER)),apxgpt,sw)
CONFIG_APXGPT_TIMER_NUM   ?= 4
CONFIG_SW_TIMER_1US_ITERS ?= 100

$(call choice,TIMER_IMPL,apxgpt sw)
$(call choice,APXGPT_TIMER_NUM,1 2 3 4 5 6)

$(call arch_only,CRYPTO_SSR,arm64)

deps-CRYPTO_KDF := CRYPTO_TZCC
deps-CRYPTO_SEJ := CRYPTO
deps-MMC_RPMB   := MMC RPMB

timer-apxgpt := common/drivers/timer/apxgpt.c
timer-sw     := common/drivers/timer/sw.c

include $(wildcard common/*/Makefile common/*/*/Makefile)
