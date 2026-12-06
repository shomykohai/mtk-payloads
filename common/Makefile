srcs-y += common/lib/debug.c
srcs-y += common/lib/libc.c

srcs-$(CONFIG_UART) += common/drivers/uart/uart.c

deps-CRYPTO_KDF := CRYPTO_TZCC
deps-CRYPTO_SEJ := CRYPTO
deps-MMC_RPMB   := MMC RPMB

srcs-$(CONFIG_CRYPTO) += common/lib/crypto/xor.c
srcs-$(CONFIG_CRYPTO) += common/lib/crypto/hmac-sha256.c
srcs-$(CONFIG_CRYPTO) += common/lib/crypto/sha256.c

srcs-$(CONFIG_CRYPTO_TZCC) += common/crypto/tzcc/tzcc.c
srcs-$(CONFIG_CRYPTO_TZCC) += common/crypto/tzcc/sbrom/sbrom.c

srcs-$(CONFIG_CRYPTO_KDF) += common/crypto/key_derive.c

srcs-$(CONFIG_CRYPTO_SEJ) += common/crypto/sej/sej.c
srcs-$(CONFIG_CRYPTO_SEJ) += common/crypto/sej/sej_hk.c
srcs-$(CONFIG_CRYPTO_SEJ) += common/crypto/sej/sej_sk.c
srcs-$(CONFIG_CRYPTO_SEJ) += common/drivers/timer/sgpt.c

$(call arch_only,CRYPTO_SSR,arm64)
srcs-$(CONFIG_CRYPTO_SSR) += common/crypto/ssr/top.c
srcs-$(CONFIG_CRYPTO_SSR) += common/crypto/ssr/kdf.c
srcs-$(CONFIG_CRYPTO_SSR) += common/crypto/ssr/pka.c
srcs-$(CONFIG_CRYPTO_SSR) += common/crypto/ssr/ccc.c
srcs-$(CONFIG_CRYPTO_SSR) += common/crypto/ssr/ssr.c

srcs-$(CONFIG_MMC) += common/drivers/mmc/mmc.c

srcs-$(CONFIG_RPMB) += common/drivers/rpmb/rpmb.c

srcs-$(CONFIG_MMC_RPMB) += common/drivers/mmc/rpmb_mmc.c

srcs-$(CONFIG_XML) += common/lib/xml.c
srcs-$(CONFIG_XML) += common/lib/yxml.c

cflags-common/lib/crypto/hmac-sha256.c += -O3
cflags-common/lib/crypto/sha256.c      += -O3
cflags-common/drivers/rpmb/rpmb.c      += -O3
cflags-common/drivers/mmc/mmc.c        += -O3
cflags-common/drivers/mmc/rpmb_mmc.c   += -O3
cflags-common/lib/xml.c                += -O3
cflags-common/lib/yxml.c               += -O3
