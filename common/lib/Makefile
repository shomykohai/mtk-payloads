srcs-y += common/lib/debug.c
srcs-y += common/lib/libc.c

srcs-$(CONFIG_XML) += common/lib/xml.c
srcs-$(CONFIG_XML) += common/lib/yxml.c

cflags-common/lib/xml.c  += $(opt_speed)
cflags-common/lib/yxml.c += $(opt_speed)
