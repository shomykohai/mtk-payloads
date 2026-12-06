CONFIG_TIMER_IMPL         ?= sw
CONFIG_SW_TIMER_1US_ITERS ?= 100

$(call choice,TIMER_IMPL,sw)

$(call arch_only,CRYPTO_SSR,arm64)

deps-CRYPTO_KDF := CRYPTO_TZCC
deps-CRYPTO_SEJ := CRYPTO
deps-MMC_RPMB   := MMC RPMB

timer-sw := common/drivers/timer/sw.c

include $(wildcard common/*/Makefile common/*/*/Makefile)
