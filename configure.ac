# Copyright (c) 2007-2026 Vincent ROGIER <vince.rogier@gmail.com>
#  
# This file is free software; as a special exception the author gives
# unlimited permission to copy and/or distribute it, with or without 
# modifications, as long as this notice is preserved.
# 
# This program is distributed in the hope that it will be useful, but
# WITHOUT ANY WARRANTY, to the extent permitted by law; without even the
# implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.

builtin(include, acocilib.m4)

AC_INIT(ocilib, m4_esyscmd([tr -d '\n' < VERSION]))

m4_pattern_allow([LT_MAJOR])

AC_CONFIG_SRCDIR([src/ocilib.c])
AC_CONFIG_AUX_DIR(config)
AC_CONFIG_HEADERS(config.h)
AC_CONFIG_MACRO_DIR([m4])
AM_INIT_AUTOMAKE([nostdinc foreign])

LT_INIT([dlopen])

AC_PROG_CC()
AC_PROG_INSTALL()

OCILIB_COMPILER_FLAGS()
OCILIB_WARNINGS()
OCILIB_SANITIZERS()
OCILIB_PATH()
OCILIB_VERSION()
OCILIB_OPTIONS()
OCILIB_ORACLE()

AC_CONFIG_FILES([
   ocilib.pc
   Makefile
   src/Makefile
   doc/html/Makefile
   doc/tutorials/Makefile
   demo/Makefile
   demo/samples/c/Makefile_ocilib_demo
   demo/samples/cpp/Makefile_ocilib_demo
   demo/apps/sqlshell/c/Makefile
   demo/apps/sqlshell/cpp/Makefile
   demo/apps/datatransfer/c/Makefile
   demo/apps/datatransfer/cpp/Makefile
   demo/apps/schemadiff/c/Makefile
   demo/apps/schemadiff/cpp/Makefile
   demo/apps/dbmonitor/c/Makefile
   demo/apps/dbmonitor/cpp/Makefile
   demo/apps/jsonstore/c/Makefile
   demo/apps/jsonstore/cpp/Makefile
   tests/Makefile
   tests/Makefile_tests
 ])

AC_OUTPUT()

