AM_CPPFLAGS = -I$(top_srcdir)/include
if ENABLE_TESTBENCH
check_PROGRAMS = regression
TESTS = regression
regression_SOURCES = regression.c
regression_LDADD = $(top_builddir)/src/libestr.la
endif
