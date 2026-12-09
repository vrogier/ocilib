# Copyright (c) 2007-2026 Vincent ROGIER <vince.rogier@gmail.com>
#
# This file is free software; as a special exception the author gives
# unlimited permission to copy and/or distribute it, with or without
# modifications, as long as this notice is preserved.
#
# This program is distributed in the hope that it will be useful, but
# WITHOUT ANY WARRANTY, to the extent permitted by law; without even the
# implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.

AUTOMAKE_OPTIONS = foreign

OCILIB_CXXFLAGS = -I@OCILIB_PREFIX@/include -D@OCILIB_IMPORT@ -D@OCILIB_CHARSET@
OCILIB_LIBS     = @ORACLE_LIBADD@ -L@OCILIB_PREFIX@/lib -locilib -lpthread

SRCS = $(wildcard *.cpp)
BINS = $(SRCS:.cpp=)

all-local: $(BINS)

%: %.cpp
	$(CXX) $(OCILIB_CXXFLAGS) -o $@ $< $(OCILIB_LIBS)

clean-local:
	rm -f $(BINS) *.o *~
