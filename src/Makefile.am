# Copyright (c) 2007-2026 Vincent ROGIER <vince.rogier@gmail.com>
#  
# This file is free software; as a special exception the author gives
# unlimited permission to copy and/or distribute it, with or without 
# modifications, as long as this notice is preserved.
# 
# This program is distributed in the hope that it will be useful, but
# WITHOUT ANY WARRANTY, to the extent permitted by law; without even the
# implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.

AM_CPPFLAGS= @ORACLE_INCLUDES@ -I$(top_srcdir)/include

lib_LTLIBRARIES= libocilib.la

libocilib_la_LIBADD= @ORACLE_LIBADD@ 
libocilib_la_SOURCES=       \
    agent.c                 \
    array.c                 \
    atomic.c                \
    authinfo.c              \
    bind.c                  \
    callback.c              \
    collection.c            \
    column.c                \
    connection.c            \
    date.c                  \
    database.c              \
    define.c                \
    dequeue.c               \
    directpath.c            \
    element.c               \
    enqueue.c               \
    environment.c           \
    error.c                 \
    errorpool.c             \
    event.c                 \
    exception.c             \
    file.c                  \
    format.c                \
    handle.c                \
    hashtable.c             \
    helpers.c               \
    interval.c              \
    iterator.c              \
    json.c                  \
    jsonnode.c              \
    list.c                  \
    log.c                   \
    lob.c                   \
    long.c                  \
    memory.c                \
    mutex.c                 \
    message.c               \
    number.c                \
    object.c                \
    ocilib.c                \
    pool.c                  \
    queue.c                 \
    reference.c             \
    resultset.c             \
    sodacollection.c        \
    sodacollectioncursor.c  \
    sodadatabase.c          \
    sodadocument.c          \
    sodadocumentcursor.c    \
    sodaoptions.c           \
    shardingkey.c           \
    statement.c             \
    stringlist.c            \
    stringutils.c           \
    stringwriter.c          \
    subscription.c          \
    once.c                  \
    threadkey.c             \
    timestamp.c             \
    transaction.c           \
    typeinfo.c              \
    xmltype.c               \
    vector.c

libocilib_la_CFLAGS= -std=gnu11 @OCILIB_EXTRA_FLAGS@ @OCILIB_WARN_FLAGS@ @OCILIB_SAN_CFLAGS@ -D@OCILIB_IMPORT@ -D@OCILIB_CHARSET@ @ORACLE_LIBNAME@ 
libocilib_la_LDFLAGS= @OCILIB_LD_FLAG@ @OCILIB_SAN_LDFLAGS@ -version-info $(LT_CURRENT):$(LT_REVISION):$(LT_AGE)


ocilibcsubdir=$(includedir)/ocilibc
ocilibcsub_HEADERS = $(top_srcdir)/include/ocilibc/*.h

ocilibcppsubdir=$(includedir)/ocilibcpp
ocilibcppsub_HEADERS = $(top_srcdir)/include/ocilibcpp/*.hpp

ocilibcppdetailsubdir=$(includedir)/ocilibcpp/detail
ocilibcppdetailsub_HEADERS = $(top_srcdir)/include/ocilibcpp/detail/*.hpp

ocilibcppdetailcoresubdir=$(includedir)/ocilibcpp/detail/core
ocilibcppdetailcoresub_HEADERS = $(top_srcdir)/include/ocilibcpp/detail/core/*.hpp

ocilibcppdetailsupportsubdir=$(includedir)/ocilibcpp/detail/support
ocilibcppdetailsupportsub_HEADERS = $(top_srcdir)/include/ocilibcpp/detail/support/*.hpp

include_HEADERS=                      	    \
    $(top_srcdir)/include/ocilib.h       	\
    $(top_srcdir)/include/ocilib.hpp
   
noinst_HEADERS=             \
    agent.h                 \
    array.h                 \
    atomic.h                \
    authinfo.h              \
    bind.h                  \
    callback.h              \
    collection.h            \
    column.h                \
    connection.h            \
    database.h              \
    date.h                  \
    define.h                \
    defs.h                  \
    dequeue.h               \
    directpath.h            \
    element.h               \
    enqueue.h               \
    environment.h           \
    error.h                 \
    errorpool.h             \
    event.h                 \
    exception.h             \
    file.h                  \
    format.h                \
    handle.h                \
    hashtable.h             \
    helpers.h               \
    import.h                \
    interval.h              \
    iterator.h              \
    json.h                  \
    jsonnode.h              \
    list.h                  \
    loader.h                \
    lob.h                   \
    log.h                   \
    long.h                  \
    macros.h                \
    memory.h                \
    mutex.h                 \
    message.h               \
    number.h                \
    once.h                  \
    object.h                \
    pool.h                  \
    queue.h                 \
    reference.h             \
    resultset.h             \
    sodacollection.h        \
    sodacollectioncursor.h  \
    sodadatabase.h          \
    sodadocument.h          \
    sodadocumentcursor.h    \
    sodaoptions.h           \
    shardingkey.h           \
    statement.h             \
    stringlist.h            \
    stringutils.h           \
    stringwriter.h          \
    subscription.h          \
    threadkey.h             \
    timestamp.h             \
    transaction.h           \
    typeinfo.h              \
    types.h                 \
    xmltype.h               \
    vector.h                \
    oci/types.h             \
    oci/defs.h              \
    oci/jsondom.h           \
    oci/api.h 

CLEANFILES = *~ 