AM_CPPFLAGS = -I$(top_srcdir)/include
if ENABLE_TESTBENCH
check_PROGRAMS = regression allocation large-search
TESTS = regression allocation large-search
regression_SOURCES = regression.c
regression_LDADD = $(top_builddir)/src/libestr.la
large_search_SOURCES = large-search.c
large_search_LDADD = $(top_builddir)/src/libestr.la
allocation_SOURCES = allocation.c
allocation_DEPENDENCIES = $(top_srcdir)/src/string.c
endif
