srcs-$(CONFIG_MMC) += common/drivers/mmc/msdc.c
srcs-$(CONFIG_MMC) += common/drivers/mmc/mmc.c
srcs-$(CONFIG_MMC_DEBUG) += common/drivers/mmc/mmc_debug.c
srcs-$(CONFIG_MMC_RPMB) += common/drivers/mmc/rpmb_mmc.c

cflags-common/drivers/mmc/msdc.c      += $(opt_copy)
cflags-common/drivers/mmc/mmc.c       += $(opt_speed)
cflags-common/drivers/mmc/mmc_debug.c += $(opt_speed)
cflags-common/drivers/mmc/rpmb_mmc.c  += $(opt_copy)
