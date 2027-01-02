
AM_CPPFLAGS = -I${top_srcdir}/include
AM_CFLAGS = ${my_CFLAGS}

DEBUG = -g

# Uncomment for debugging TODO: configure option
#AM_CFLAGS += $(DEBUG)

lib_LTLIBRARIES = libestr.la

libestr_la_SOURCES = \
	libestr.c \
	string.c

libestr_la_LIBADD = 
# Two additive search interfaces; all previous interfaces remain supported.
libestr_la_LDFLAGS = -version-info 1:0:1

include_HEADERS = 
