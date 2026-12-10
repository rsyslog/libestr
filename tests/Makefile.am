AM_CPPFLAGS = -I$(top_srcdir)/include
if ENABLE_TESTBENCH
check_PROGRAMS = regression allocation
TESTS = regression allocation
regression_SOURCES = regression.c
regression_LDADD = $(top_builddir)/src/libestr.la
allocation_SOURCES = allocation.c
allocation_DEPENDENCIES = $(top_srcdir)/src/string.c
endif
