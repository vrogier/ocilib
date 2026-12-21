/*
 * OCILIB - C Driver for Oracle (C Wrapper for Oracle OCI)
 *
 * Website: http://www.ocilib.net
 *
 * Copyright (c) 2007-2026 Vincent ROGIER <vince.rogier@gmail.com>
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/*
 * IMPORTANT NOTICE
 *
 * THIS FILE CONTAINS CONSTANTS AND STRUCTURES DECLARATIONS THAT WERE
 * PICKED UP FROM ORACLE PUBLIC HEADER FILES.
 *
 * SO THE CONTENT OF THIS FILE MAY BE UNDER ORACLE COPYRIGHT AND THE
 * DECLARATIONS REPRODUCED HERE ARE ORIGINALLY WRITTEN BY ORACLE CORPORATION
 *
 * THE AUTHOR OF OCILIB LIBRARY HAS NOT WRITTEN THE CONTENT OF THIS
 * FILE AND HAS PARTIALLY INTEGRATED SOME ORACLE OCI DEFINITIONS TO 
 * ALLOW COMPILATION OF THIS OPEN SOURCE LIBRARY WITHOUT HAVING
 * ORACLE PRODUCTS INSTALLED ON DEVELOPMENT ENVIRONMENTS
 *
 */

#ifndef OCILIB_OCI_DEFS_H_INCLUDED
#define OCILIB_OCI_DEFS_H_INCLUDED

#include "types.h"

/*---------------------------------------------------------------------------
                     PUBLIC TYPES AND CONSTANTS
  ---------------------------------------------------------------------------*/

/* input data types */

#define SQLT_CHR  1                        /* (ORANET TYPE) character string */
#define SQLT_NUM  2                          /* (ORANET TYPE) oracle numeric */
#define SQLT_INT  3                                 /* (ORANET TYPE) integer */
#define SQLT_FLT  4                   /* (ORANET TYPE) Floating point number */
#define SQLT_STR  5                                /* zero terminated string */
#define SQLT_VNU  6                        /* NUM with preceding length byte */
#define SQLT_PDN  7                  /* (ORANET TYPE) Packed Decimal Numeric */
#define SQLT_LNG  8                                                  /* long */
#define SQLT_VCS  9                             /* Variable character string */
#define SQLT_NON  10                      /* Null/empty PCC Descriptor entry */
#define SQLT_RID  11                                                /* rowid */
#define SQLT_DAT  12                                /* date in oracle format */
#define SQLT_VBI  15                                 /* binary in VCS format */
#define SQLT_BFLOAT 21                                 /* Native Binary float*/
#define SQLT_BDOUBLE 22                              /* Native binary double */
#define SQLT_BIN  23                                  /* binary data(DTYBIN) */
#define SQLT_LBI  24                                          /* long binary */
#define SQLT_UIN  68                                     /* unsigned integer */
#define SQLT_SLS  91                        /* Display sign leading separate */
#define SQLT_LVC  94                                  /* Longer longs (char) */
#define SQLT_LVB  95                                   /* Longer long binary */
#define SQLT_AFC  96                                      /* Ansi fixed char */
#define SQLT_AVC  97                                        /* Ansi Var char */
#define SQLT_IBFLOAT  100                          /* binary float canonical */
#define SQLT_IBDOUBLE 101                         /* binary double canonical */
#define SQLT_CUR  102                                        /* cursor  type */
#define SQLT_RDD  104                                    /* rowid descriptor */
#define SQLT_LAB  105                                          /* label type */
#define SQLT_OSL  106                                        /* oslabel type */

#define SQLT_NTY  108                                   /* named object type */
#define SQLT_REF  110                                            /* ref type */
#define SQLT_CLOB 112                                       /* character lob */
#define SQLT_BLOB 113                                          /* binary lob */
#define SQLT_BFILEE 114                                   /* binary file lob */
#define SQLT_CFILEE 115                                /* character file lob */
#define SQLT_RSET 116                                     /* result set type */
#define SQLT_JSON 119                                    /* native JSON type */
#define SQLT_NCO  122      /* named collection type (varray or nested table) */
#define SQLT_VEC  127                                  /* native VECTOR type */
#define SQLT_VST  155                                      /* OCIString type */
#define SQLT_ODT  156                                        /* OCIDate type */

/* datetimes and intervals */
#define SQLT_DATE                      184                      /* ANSI Date */
#define SQLT_TIME                      185                           /* TIME */
#define SQLT_TIME_TZ                   186            /* TIME WITH TIME ZONE */
#define SQLT_TIMESTAMP                 187                      /* TIMESTAMP */
#define SQLT_TIMESTAMP_TZ              188       /* TIMESTAMP WITH TIME ZONE */
#define SQLT_INTERVAL_YM               189         /* INTERVAL YEAR TO MONTH */
#define SQLT_INTERVAL_DS               190         /* INTERVAL DAY TO SECOND */
#define SQLT_TIMESTAMP_LTZ             232        /* TIMESTAMP WITH LOCAL TZ */

/* cxcheng: this has been added for backward compatibility -
   it needs to be here because ocidfn.h can get included ahead of sqldef.h */
#define SQLT_FILE SQLT_BFILEE                              /* binary file lob */
#define SQLT_CFILE SQLT_CFILEE
#define SQLT_BFILE SQLT_BFILEE

#define SQLT_PNTY   241               /* pl/sql representation of named types */

/* some pl/sql specific types */
#define SQLT_REC    250                     /* pl/sql 'record' (or %rowtype) */
#define SQLT_TAB    251                            /* pl/sql 'indexed table' */
#define SQLT_BOL    252                                  /* pl/sql 'boolean' */

/* CHAR/NCHAR/VARCHAR2/NVARCHAR2/CLOB/NCLOB char set "form" information */
#define SQLCS_IMPLICIT 1     /* for CHAR, VARCHAR2, CLOB w/o a specified set */
#define SQLCS_NCHAR    2                  /* for NCHAR, NCHAR VARYING, NCLOB */
#define SQLCS_EXPLICIT 3   /* for CHAR, etc, with "CHARACTER SET ..." syntax */
#define SQLCS_FLEXIBLE 4                 /* for PL/SQL "flexible" parameters */
#define SQLCS_LIT_NULL 5          /* for type check of NULL and empty_clob() */

/*-----------------------------Handle Types----------------------------------*/
/* handle types range from 1 - 49 */
#define OCI_HTYPE_FIRST          1             /* start value of handle type */
#define OCI_HTYPE_ENV            1                     /* environment handle */
#define OCI_HTYPE_ERROR          2                           /* error handle */
#define OCI_HTYPE_SVCCTX         3                         /* service handle */
#define OCI_HTYPE_STMT           4                       /* statement handle */
#define OCI_HTYPE_BIND           5                            /* bind handle */
#define OCI_HTYPE_DEFINE         6                          /* define handle */
#define OCI_HTYPE_DESCRIBE       7                        /* describe handle */
#define OCI_HTYPE_SERVER         8                          /* server handle */
#define OCI_HTYPE_SESSION        9                  /* authentication handle */
#define OCI_HTYPE_AUTHINFO      OCI_HTYPE_SESSION  /* SessionGet auth handle */
#define OCI_HTYPE_SUBSCRIPTION  13                    /* subscription handle */
#define OCI_HTYPE_DIRPATH_CTX   14                    /* direct path context */
#define OCI_HTYPE_DIRPATH_COLUMN_ARRAY 15        /* direct path column array */
#define OCI_HTYPE_DIRPATH_STREAM       16              /* direct path stream */
#define OCI_HTYPE_TRANS         10                     /* transaction handle */
#define OCI_HTYPE_CPOOL         26                 /* connection pool handle */
#define OCI_HTYPE_SPOOL         27                    /* session pool handle */
#define OCI_HTYPE_ADMIN         28                           /* admin handle */
#define OCI_HTYPE_EVENT         29                        /* HA event handle */
#define OCI_HTYPE_SODA_COLLECTION      30         /* SODA: Collection handle */
#define OCI_HTYPE_SODA_DOCUMENT        31           /* SODA: Document handle */
#define OCI_HTYPE_SODA_COLL_CURSOR     32  /* SODA: Collection Cursor handle */
#define OCI_HTYPE_SODA_OPER_OPTIONS    33  /* SODA: Operation options handle */
#define OCI_HTYPE_SODA_OUTPUT_OPTIONS  34     /* SODA: Output options handle */
#define OCI_HTYPE_SODA_METADATA        35           /* SODA: Metadata handle */
#define OCI_HTYPE_SODA_DOC_CURSOR      36    /* SODA: Document cursor handle */

/*-------------------------Descriptor Types----------------------------------*/

#define OCI_DTYPE_LOB 50                                     /* lob  locator */
#define OCI_DTYPE_PARAM 53  /* a parameter descriptor obtained from ocigparm */
#define OCI_DTYPE_ROWID  54                              /* rowid descriptor */
#define OCI_DTYPE_FILE 56                                /* File Lob locator */
#define OCI_DTYPE_AQENQ_OPTIONS 57                        /* enqueue options */
#define OCI_DTYPE_AQDEQ_OPTIONS 58                        /* dequeue options */
#define OCI_DTYPE_AQMSG_PROPERTIES 59                  /* message properties */
#define OCI_DTYPE_AQAGENT 60                                     /* aq agent */
#define OCI_DTYPE_INTERVAL_YM 62                      /* Interval year month */
#define OCI_DTYPE_INTERVAL_DS 63                      /* Interval day second */
#define OCI_DTYPE_AQNFY_DESCRIPTOR  64               /* AQ notify descriptor */
#define OCI_DTYPE_DATE 65                                            /* Date */
#define OCI_DTYPE_TIME 66                                            /* Time */
#define OCI_DTYPE_TIME_TZ 67                           /* Time with timezone */
#define OCI_DTYPE_TIMESTAMP 68                                  /* Timestamp */
#define OCI_DTYPE_TIMESTAMP_TZ 69                 /* Timestamp with timezone */
#define OCI_DTYPE_TIMESTAMP_LTZ 70                /* Timestamp with local tz */
#define OCI_DTYPE_CHDES 77             /* Top level change notification desc */
#define OCI_DTYPE_TABLE_CHDES   78                /* Table change descriptor */
#define OCI_DTYPE_ROW_CHDES     79                 /* Row change descriptor  */
#define OCI_DTYPE_SHARDING_KEY  83 /* Sharding/Super Sharding Key Descriptor */
#define OCI_DTYPE_SHARD_INST    84              /* Shard Instance Descriptor */
#define OCI_DTYPE_VECTOR        87                 /* Vector Descriptor Type */
#define OCI_DTYPE_JSON          85                      /* JSON descriptor */

/*---------------------------------------------------------------------------*/

/*--------------------------------LOB types ---------------------------------*/
#define OCI_TEMP_BLOB 1                /* LOB type - BLOB ------------------ */
#define OCI_TEMP_CLOB 2                /* LOB type - CLOB ------------------ */
/*---------------------------------------------------------------------------*/

/*--------------------------Attribute Types----------------------------------*/

#define OCI_ATTR_OBJECT   2 /* is the environment initialized in object mode */
#define OCI_ATTR_SQLCODE  4                                  /* the SQL verb */
#define OCI_ATTR_ENV  5                            /* the environment handle */
#define OCI_ATTR_SERVER 6                               /* the server handle */
#define OCI_ATTR_SESSION 7                        /* the user session handle */
#define OCI_ATTR_TRANS   8                         /* the transaction handle */
#define OCI_ATTR_ROW_COUNT   9                  /* the rows processed so far */
#define OCI_ATTR_SQLFNCODE 10               /* the SQL verb of the statement */
#define OCI_ATTR_PREFETCH_ROWS  11    /* sets the number of rows to prefetch */
#define OCI_ATTR_NESTED_PREFETCH_ROWS 12 /* the prefetch rows of nested table*/
#define OCI_ATTR_PREFETCH_MEMORY 13         /* memory limit for rows fetched */
#define OCI_ATTR_NESTED_PREFETCH_MEMORY 14   /* memory limit for nested rows */
#define OCI_ATTR_PDSCL          16                   /* packed decimal scale */
#define OCI_ATTR_FSPRECISION OCI_ATTR_PDSCL

/* fs prec for datetime data types */
#define OCI_ATTR_PDPRC          17                  /* packed decimal format */
#define OCI_ATTR_LFPRECISION OCI_ATTR_PDPRC

/* fs prec for datetime data types */

#define OCI_ATTR_PARAM_COUNT 18       /* number of column in the select list */
#define OCI_ATTR_ROWID   19                                     /* the rowid */
#define OCI_ATTR_CHARSET  20                      /* the character set value */
#define OCI_ATTR_USERNAME 22                           /* username attribute */
#define OCI_ATTR_PASSWORD 23                           /* password attribute */
#define OCI_ATTR_STMT_TYPE   24                            /* statement type */
#define OCI_ATTR_XID     27           /* XOPEN defined global transaction id */
#define OCI_ATTR_CHARSET_ID 31                           /* Character Set ID */
#define OCI_ATTR_CHARSET_FORM 32                       /* Character Set Form */
#define OCI_ATTR_MAXDATA_SIZE 33       /* Maximumsize of data on the server  */
#define OCI_ATTR_ROWS_RETURNED 42

#define OCI_ATTR_FOCBK        43              /* Failover Callback attribute */


/* Number of rows returned in current iter - for Bind handles */

#define OCI_ATTR_LOBEMPTY               45                    /* empty lob ? */

#define OCI_ATTR_VISIBILITY             47                     /* visibility */
#define OCI_ATTR_RELATIVE_MSGID         48            /* relative message id */
#define OCI_ATTR_SEQUENCE_DEVIATION     49             /* sequence deviation */

#define OCI_ATTR_CONSUMER_NAME          50                  /* consumer name */
#define OCI_ATTR_DEQ_MODE               51                   /* dequeue mode */
#define OCI_ATTR_NAVIGATION             52                     /* navigation */
#define OCI_ATTR_WAIT                   53                           /* wait */
#define OCI_ATTR_DEQ_MSGID              54             /* dequeue message id */

#define OCI_ATTR_PRIORITY               55                       /* priority */
#define OCI_ATTR_DELAY                  56                          /* delay */
#define OCI_ATTR_EXPIRATION             57                     /* expiration */
#define OCI_ATTR_CORRELATION            58                 /* correlation id */
#define OCI_ATTR_ATTEMPTS               59                  /* # of attempts */
#define OCI_ATTR_RECIPIENT_LIST         60                 /* recipient list */
#define OCI_ATTR_EXCEPTION_QUEUE        61           /* exception queue name */
#define OCI_ATTR_ENQ_TIME               62 /* enqueue time (only OCIAttrGet) */
#define OCI_ATTR_MSG_STATE              63 /* message state (only OCIAttrGet) */
/* NOTE: 64-66 used below */
#define OCI_ATTR_AGENT_NAME             64                     /* agent name */
#define OCI_ATTR_AGENT_ADDRESS          65                  /* agent address */
#define OCI_ATTR_AGENT_PROTOCOL         66                 /* agent protocol */
#define OCI_ATTR_USER_PROPERTY          67                  /* user property */
#define OCI_ATTR_SENDER_ID              68                      /* sender id */
#define OCI_ATTR_ORIGINAL_MSGID         69            /* original message id */
#define OCI_ATTR_QUEUE_NAME             70                     /* queue name */

#define OCI_ATTR_NUM_DML_ERRORS         73       /* num of errs in array DML */
#define OCI_ATTR_DML_ROW_OFFSET         74        /* row offset in the array */

#define OCI_ATTR_DATEFORMAT             75     /* default date format string */
#define OCI_ATTR_BUF_ADDR               76                 /* buffer address */
#define OCI_ATTR_BUF_SIZE               77                    /* buffer size */
#define OCI_ATTR_NUM_ROWS               81 /* number of rows in column array */
#define OCI_ATTR_COL_COUNT              82 /* columns of column array
                                                     processed so far.       */

#define OCI_ATTR_STREAM_OFFSET          83  /* str off of last row processed */
#define OCI_ATTR_SUBSCR_NAME            94           /* name of subscription */
#define OCI_ATTR_SUBSCR_CALLBACK        95            /* associated callback */
#define OCI_ATTR_SUBSCR_CTX             96    /* associated callback context */
#define OCI_ATTR_SUBSCR_PAYLOAD         97             /* associated payload */
#define OCI_ATTR_SUBSCR_NAMESPACE       98           /* associated namespace */

#define OCI_ATTR_NUM_COLS              102              /* number of columns */
#define OCI_ATTR_LIST_COLUMNS          103   /* parameter of the column list */
#define OCI_ATTR_COL_PROPERTIES        104              /* column properties */
#define OCI_ATTR_REF_TDO               110     /* REF to the type descriptor */
#define OCI_ATTR_LINK                  111         /* the database link name */
#define OCI_ATTR_NUM_PARAMS            121           /* number of parameters */

#define OCI_ATTR_PTYPE                 123      /* type of info described by */
#define OCI_ATTR_PARAM                 124           /* parameter descriptor */
#define OCI_ATTR_PARSE_ERROR_OFFSET    129             /* Parse Error offset */

#define OCI_ATTR_SERVER_STATUS         143        /* state of the server hdl */
#define OCI_ATTR_STATEMENT             144      /* statement txt in stmt hdl */

#define OCI_ATTR_SUBSCR_RECPTPROTO     149         /* protocol for recipient */

#define OCI_ATTR_CURRENT_POSITION      164      /* for scrollable result sets*/
#define OCI_ATTR_STMTCACHESIZE         176         /* size of the stmt cache */

#define OCI_ATTR_CONN_NOWAIT           178
#define OCI_ATTR_CONN_BUSY_COUNT       179
#define OCI_ATTR_CONN_OPEN_COUNT       180
#define OCI_ATTR_CONN_TIMEOUT          181
#define OCI_ATTR_STMT_STATE            182
#define OCI_ATTR_CONN_MIN              183
#define OCI_ATTR_CONN_MAX              184
#define OCI_ATTR_CONN_INCR             185
#define OCI_ATTR_BIND_COUNT            190        /* number of bind postions */
#define OCI_ATTR_SUBSCR_RECPTPRES      195
#define OCI_ATTR_ROWS_FETCHED          197      /* rows fetched in last call */
#define OCI_ATTR_SPOOL_STMTCACHESIZE   208        /*Stmt cache size of pool  */

#define OCI_ATTR_TYPECODE              216           /* object or collection */
#define OCI_ATTR_COLLECTION_TYPECODE   217         /* varray or nested table */
#define OCI_ATTR_IS_PREDEFINED_TYPE    221              /* a predefined type */

#define OCI_ATTR_SUBSCR_TIMEOUT        227                        /* Timeout */

#define OCI_ATTR_COLLECTION_ELEMENT    227     /* has a collection attribute */
#define OCI_ATTR_NUM_TYPE_ATTRS        228      /* number of attribute types */
#define OCI_ATTR_LIST_TYPE_ATTRS       229        /* list of type attributes */

#define OCI_ATTR_DESC_PUBLIC           250                  /* public object */

#define OCI_ATTR_IS_SUBTYPE            258             /* Is this a subtype? */
#define OCI_ATTR_SUPERTYPE_SCHEMA_NAME 259   /* Name of the supertype schema */
#define OCI_ATTR_SUPERTYPE_NAME        260          /* Name of the supertype */

#define OCI_ATTR_CLIENT_IDENTIFIER     278       /* value of client id to set*/

#define OCI_ATTR_IS_FINAL_TYPE         279                /* is final type ? */

#define OCI_ATTR_CHAR_USED             285          /* char length semantics */
#define OCI_ATTR_CHAR_SIZE             286                    /* char length */

#define OCI_ATTR_EVTCBK                304                    /* ha callback */
#define OCI_ATTR_EVTCTX                305            /* ctx for ha callback */

#define OCI_ATTR_SPOOL_TIMEOUT         308                /* session timeout */
#define OCI_ATTR_SPOOL_GETMODE         309               /* session get mode */
#define OCI_ATTR_SPOOL_BUSY_COUNT      310             /* busy session count */
#define OCI_ATTR_SPOOL_OPEN_COUNT      311             /* open session count */
#define OCI_ATTR_SPOOL_MIN             312              /* min session count */
#define OCI_ATTR_SPOOL_MAX             313              /* max session count */
#define OCI_ATTR_SPOOL_INCR            314        /* session increment count */

#define OCI_ATTR_TRANSACTION_NO        365              /* AQ enq txn number */

#define OCI_ATTR_MODULE                366             /* module for tracing */
#define OCI_ATTR_ACTION                367             /* action for tracing */
#define OCI_ATTR_CLIENT_INFO           368                    /* client info */

#define OCI_ATTR_ADMIN_PFILE           389         /* client-side param file */

#define OCI_ATTR_SUBSCR_PORTNO         390       /* port no to listen        */

#define OCI_ATTR_SUBSCR_IPADDR         452       /* ip address to listen on  */
#define OCI_ATTR_UB8_ROW_COUNT         457       /* 64-bit row count (12.1+) */

#define OCI_ATTR_HOSTNAME              390           /* SYS_CONTEXT hostname */
#define OCI_ATTR_DBNAME                391             /* SYS_CONTEXT dbname */
#define OCI_ATTR_INSTNAME              392      /* SYS_CONTEXT instance name */
#define OCI_ATTR_SERVICENAME           393       /* SYS_CONTEXT service name */
#define OCI_ATTR_INSTSTARTTIME         394 /* v$instance instance start time */
#define OCI_ATTR_HA_TIMESTAMP          395                     /* event time */
#define OCI_ATTR_DBDOMAIN              399                      /* db domain */
#define OCI_ATTR_EVENTTYPE             400                     /* event type */
#define OCI_ATTR_HA_SOURCE             401
#define OCI_ATTR_HA_STATUS             402
#define OCI_ATTR_HA_SRVFIRST           403
#define OCI_ATTR_HA_SRVNEXT            404
#define OCI_ATTR_TAF_ENABLED           405
#define OCI_ATTR_DRIVER_NAME           424                    /* Driver Name */

#define OCI_ATTR_SEND_TIMEOUT          435           /* NS send timeout */
#define OCI_ATTR_RECEIVE_TIMEOUT       436        /* NS receive timeout */

#define OCI_ATTR_SPOOL_AUTH            460      /* Auth handle on pool handle*/

#define OCI_ATTR_IMPLICIT_RESULT_COUNT 463


/*--------- Attributes related to LOB prefetch------------------------------ */
#define OCI_ATTR_DEFAULT_LOBPREFETCH_SIZE     438   /* default prefetch size */
#define OCI_ATTR_LOBPREFETCH_SIZE             439           /* prefetch size */
#define OCI_ATTR_LOBPREFETCH_LENGTH           440 /* prefetch length & chunk */

/* session handle attribute */
#define OCI_ATTR_MAX_OPEN_CURSORS          471

/* add attribute for DBOP: DataBase OPeration */
#define OCI_ATTR_DBOP                      485

#define OCI_ATTR_SHARDING_KEY              496
           /* Sharding Key (OCIShardingKey *) attribute of OCIAuth/OCISvcCtx */
#define OCI_ATTR_SUPER_SHARDING_KEY        497
     /* Super Sharding Key (OCIShardingKey *) attribute of OCIAuth/OCISvcCtx */
#define OCI_ATTR_SHARDING_KEY_B64          498
               /* Base64 Sharding Key: read only attribute of OCIShardingKey */
#define OCI_ATTR_SHARD_HAS_WRITABLECHUNK   505

#define OCI_ATTR_COLLATION_ID              499               /* Collation ID */
#define OCI_ATTR_SQL_ID                    504        /* SQL ID in text form */
#define OCI_ATTR_LOB_REMOTE                520               /* remote lob ? */
#define OCI_ATTR_CALL_TIMEOUT              531

/* OCI SODA collection and metadata attributes */
#define OCI_ATTR_SODA_COLL_NAME            535
#define OCI_ATTR_SODA_DESCRIPTOR           536
#define OCI_ATTR_SODA_SCHEMA               537
#define OCI_ATTR_SODA_TABLE_NAME           538
#define OCI_ATTR_SODA_VIEW_NAME            539
#define OCI_ATTR_SODA_TABLESPACE           540
#define OCI_ATTR_SODA_STORAGE_INIT_SIZE    541
#define OCI_ATTR_SODA_STORAGE_INC_PCT      542
#define OCI_ATTR_SODA_KEY_COL_NAME         543
#define OCI_ATTR_SODA_KEY_SQL_TYPE         544
#define OCI_ATTR_SODA_KEY_MAX_LEN          545
#define OCI_ATTR_SODA_KEY_ASSIGN_METHOD    546
#define OCI_ATTR_SODA_KEY_SEQ_NAME         547
#define OCI_ATTR_SODA_CTNT_COL_NAME        548
#define OCI_ATTR_SODA_CTNT_SQL_TYPE        549
#define OCI_ATTR_SODA_CTNT_MAX_LEN         550
#define OCI_ATTR_SODA_CTNT_VALIDATION      551
#define OCI_ATTR_SODA_CTNT_COMPRESS        552
#define OCI_ATTR_SODA_CTNT_CACHE           553
#define OCI_ATTR_SODA_CTNT_ENCRYPT         554
#define OCI_ATTR_SODA_CTNT_TABLESPACE      555
#define OCI_ATTR_SODA_VERSION_COL_NAME     556
#define OCI_ATTR_SODA_VERSION_METHOD       557
#define OCI_ATTR_SODA_MODTIME_COL_NAME     558
#define OCI_ATTR_SODA_MODTIME_INDEX        559
#define OCI_ATTR_SODA_CRTIME_COL_NAME      560
#define OCI_ATTR_SODA_MTYPE_COL_NAME       561
#define OCI_ATTR_SODA_READONLY             562

/* OCI SODA document attributes */
#define OCI_ATTR_SODA_KEY                  563
#define OCI_ATTR_SODA_LASTMOD_TIMESTAMP    564
#define OCI_ATTR_SODA_CREATE_TIMESTAMP     565
#define OCI_ATTR_SODA_VERSION              566
#define OCI_ATTR_SODA_CONTENT              567
#define OCI_ATTR_SODA_JSON_CHARSET_ID      568
#define OCI_ATTR_SODA_DETECT_JSON_ENC      569
#define OCI_ATTR_SODA_MEDIA_TYPE           571
#define OCI_ATTR_SODA_CTNT_FORMAT          572

/* OCI SODA operation options attributes */
#define OCI_ATTR_SODA_FETCH_ARRAY_SIZE     573
#define OCI_ATTR_SODA_AS_OF_SCN            574
#define OCI_ATTR_SODA_AS_OF_TSTAMP         575
#define OCI_ATTR_SODA_FILTER               576
#define OCI_ATTR_SODA_SKIP                 577
#define OCI_ATTR_SODA_LIMIT                578
#define OCI_ATTR_SODA_LOCK                 579

/* OCI SODA output options attributes */
#define OCI_ATTR_SODA_DOC_COUNT            593

/* OCI SODA later attributes */
#define OCI_ATTR_SODA_METADATA_CACHE       624
#define OCI_ATTR_SODA_HINT                 627
#define OCI_ATTR_SODA_SAMPLE_PCT           631
#define OCI_ATTR_SODA_SAMPLE_SEED          632
#define OCI_ATTR_SODA_SAMPLE_METHOD        633
#define OCI_ATTR_SODA_CLIENT_ERROR         673
#define OCI_ATTR_SODA_DUALITY_VIEW_NAME    674
#define OCI_ATTR_SODA_JSON_DESC            675
#define OCI_ATTR_SODA_KEY_PATH             682
#define OCI_ATTR_SODA_NATIVE               704

#define OCI_ATTR_VECTOR_DIMENSION          695   /* Dimension of vector type */
#define OCI_ATTR_VECTOR_DATA_FORMAT        696   /* Format of data in vector */
#define OCI_ATTR_VECTOR_PROPERTY           697          /* vector properties */
#define OCI_ATTR_VECTOR_MAX_STRING_SIZE    712 /* max size of vector as text */
#define OCI_ATTR_VECTOR_SPARSE_DIMENSION   717  /* Sparse dimension of vector */

/*------- Temporary attribute value for UCS2/UTF16 character set ID -------- */

#define OCI_UCS2ID                     1000               /* UCS2 charset ID */
#define OCI_UTF16ID                    1000              /* UTF16 charset ID */

/*-------------------------Credential Types----------------------------------*/

#define OCI_CRED_RDBMS      1                  /* database username/password */
#define OCI_CRED_EXT        2             /* externally provided credentials */
#define OCI_CRED_PROXY      3                        /* proxy authentication */

/* proxy authentication - values verified against Oracle 23ai oci.h */
#define OCI_ATTR_PROXY_CREDENTIALS      99    /* proxy session handle for n-tier shared sessions */
#define OCI_ATTR_INITIAL_CLIENT_ROLES   100   /* initial client roles array (session/authp) */
#define OCI_ATTR_CERTIFICATE            169   /* X.509 certificate, binary DER (session/authp) */
#define OCI_ATTR_DISTINGUISHED_NAME     300   /* X.509 distinguished name (session/authp) */
#define OCI_ATTR_PROXY_CLIENT           416   /* proxy client user name (session/authp) */

/* token based authentication - values verified against Oracle 23ai oci.h */
#define OCI_ATTR_TOKEN                  636   /* PoP or bearer token (authp) */
#define OCI_ATTR_IAM_PRIVKEY            637   /* IAM private key, PEM text (authp) */
#define OCI_ATTR_TOKEN_CBK              638   /* token renewal callback (authp) */
#define OCI_ATTR_TOKEN_CBKCTX           639   /* token renewal callback context (authp) */
#define OCI_ATTR_TOKEN_ISBEARER         657   /* token is a bearer token (authp) */

/*------------------------Error Return Values--------------------------------*/

#define OCI_SUCCESS 0                      /* maps to SQL_SUCCESS of SAG CLI */
#define OCI_SUCCESS_WITH_INFO 1             /* maps to SQL_SUCCESS_WITH_INFO */
#define OCI_NO_DATA 100                               /* maps to SQL_NO_DATA */
#define OCI_ERROR (-1 )                                 /* maps to SQL_ERROR */
#define OCI_INVALID_HANDLE (-2)                /* maps to SQL_INVALID_HANDLE */
#define OCI_NEED_DATA 99                            /* maps to SQL_NEED_DATA */
#define OCI_STILL_EXECUTING (-3123 )                 /* OCI would block error */

/*---------------- Server Handle Attribute Values ---------------------------*/

#define OCI_SERVER_NOT_CONNECTED    0x0
#define OCI_SERVER_NORMAL           0x1

/*--------------------- User Callback Return Values -------------------------*/
#define OCI_CONTINUE (-24200)  /* Continue with the body of the OCI function */

/*------------------------Attach Modes---------------------------------------*/

#define OCI_CPOOL            0x0200  /* Attach using server handle from pool */

/*------------------------------ OCI SODA Modes ------------------------------*/

#define OCI_SODA_ATOMIC_COMMIT             0x00000001
#define OCI_SODA_COLL_CREATE_MAP           0x00010000
#define OCI_SODA_INDEX_DROP_FORCE          0x00010000
#define OCI_SODA_COLL_DROP_PURGE           0x00010000
#define OCI_SODA_COLL_DROP_MAPPED_TABLE    0x00020000
#define OCI_SODA_TRUNCATE_REUSE_STORAGE    0x00010000

/* OCI SODA Document flags */
#define OCI_SODA_DETECT_JSON_ENC           0x00000001
#define OCI_SODA_AS_STORED                 0x00000002
#define OCI_SODA_AS_AL32UTF8               0x00000004
#define OCI_SODA_JSON_DESC                 0x00000008

/* OCI SODA key validation methods */
#define OCI_SODA_KEY_METHOD_UUID           1
#define OCI_SODA_KEY_METHOD_GUID           2
#define OCI_SODA_KEY_METHOD_SEQUENCE       3
#define OCI_SODA_KEY_METHOD_CLIENT         4
#define OCI_SODA_KEY_METHOD_SERVER         5
#define OCI_SODA_KEY_METHOD_EMBED_OID      6

/* OCI SODA JSON content validation methods */
#define OCI_SODA_JSON_VALIDATION_STRICT    1
#define OCI_SODA_JSON_VALIDATION_LAX       2
#define OCI_SODA_JSON_VALIDATION_STD       3

/* OCI SODA LOB compression levels */
#define OCI_SODA_LOB_COMPRESS_NONE         1
#define OCI_SODA_LOB_COMPRESS_HIGH         2
#define OCI_SODA_LOB_COMPRESS_MEDIUM       3
#define OCI_SODA_LOB_COMPRESS_LOW          4

/* OCI SODA LOB encryption mechanisms */
#define OCI_SODA_LOB_ENCRYPT_NONE          1
#define OCI_SODA_LOB_ENCRYPT_3DES168       2
#define OCI_SODA_LOB_ENCRYPT_AES128        3
#define OCI_SODA_LOB_ENCRYPT_AES192        4
#define OCI_SODA_LOB_ENCRYPT_AES256        5

/* OCI SODA version generation methods */
#define OCI_SODA_VERSION_UUID              1
#define OCI_SODA_VERSION_TIMESTAMP         2
#define OCI_SODA_VERSION_MD5               3
#define OCI_SODA_VERSION_SHA256            4
#define OCI_SODA_VERSION_SEQUENTIAL        5
#define OCI_SODA_VERSION_NONE              6

/* OCI SODA DataGuide formats */
#define OCI_SODA_DG_FMT_HIERARCHICAL       1
#define OCI_SODA_DG_FMT_FLAT               2

/* OCI SODA DataGuide flags */
#define OCI_SODA_DATAGUIDE_PRETTY          0x00000001
#define OCI_SODA_DATAGUIDE_GEOJSON         0x00000002
#define OCI_SODA_DATAGUIDE_GATHER_STATS    0x00000004

/* OCI SODA sampling method */
#define OCI_SODA_SAMPLE_METHOD_ROW         1
#define OCI_SODA_SAMPLE_METHOD_BLOCK       2
#define OCI_SODA_SAMPLE_NO_SEED           -1

/* OCI SODA misc */
#define OCI_SODA_TIMESTAMP_MAXSIZE         32

/* OCI JSON formats */
#define OCI_JSON_FORMAT_JSON               0
#define OCI_JSON_FORMAT_OSON               1

/*------------------DateTime and Interval check Error codes------------------*/

#define   OCI_DT_INVALID_DAY         0x1                          /* Bad day */
#define   OCI_DT_DAY_BELOW_VALID     0x2      /* Bad DAy Low/high bit (1=low)*/
#define   OCI_DT_INVALID_MONTH       0x4                       /*  Bad MOnth */
#define   OCI_DT_MONTH_BELOW_VALID   0x8   /* Bad MOnth Low/high bit (1=low) */
#define   OCI_DT_INVALID_YEAR        0x10                        /* Bad YeaR */
#define   OCI_DT_YEAR_BELOW_VALID    0x20  /*  Bad YeaR Low/high bit (1=low) */
#define   OCI_DT_INVALID_HOUR        0x40                       /*  Bad HouR */
#define   OCI_DT_HOUR_BELOW_VALID    0x80   /* Bad HouR Low/high bit (1=low) */
#define   OCI_DT_INVALID_MINUTE      0x100                     /* Bad MiNute */
#define   OCI_DT_MINUTE_BELOW_VALID  0x200 /*Bad MiNute Low/high bit (1=low) */
#define   OCI_DT_INVALID_SECOND      0x400                    /*  Bad SeCond */
#define   OCI_DT_SECOND_BELOW_VALID  0x800  /*bad second Low/high bit (1=low)*/
#define   OCI_DT_DAY_MISSING_FROM_1582 0x1000

/*  Day is one of those "missing" from 1582 */
#define   OCI_DT_YEAR_ZERO           0x2000       /* Year may not equal zero */
#define   OCI_DT_INVALID_TIMEZONE    0x4000                 /*  Bad Timezone */
#define   OCI_DT_INVALID_FORMAT      0x8000         /* Bad date format input */

/*------------------------Scrollable Cursor Fetch Options-------------------
 * For non-scrollable cursor, the only valid (and default) orientation is
 * OCI_FETCH_NEXT
 */
#define OCI_FETCH_CURRENT     0x01           /* refetching current position  */
#define OCI_FETCH_NEXT        0x02                               /* next row */
#define OCI_FETCH_FIRST       0x04            /* first row of the result set */
#define OCI_FETCH_LAST        0x08         /* the last row of the result set */
#define OCI_FETCH_PRIOR       0x10   /* the previous row relative to current */
#define OCI_FETCH_ABSOLUTE    0x20             /* absolute offset from first */
#define OCI_FETCH_RELATIVE    0x40             /* offset relative to current */
#define OCI_FETCH_RESERVED_1  0x80                               /* reserved */

/*------------------------Parse mode ----------------------------------------*/

#define OCI_NTV_SYNTAX 1    /* Use what so ever is the native lang of server */

/*------------------------Bind and Define Options----------------------------*/

#define OCI_DATA_AT_EXEC      0x00000002             /* data at execute time */
#define OCI_DYNAMIC_FETCH     0x00000002                /* fetch dynamically */
#define OCI_PIECEWISE         0x00000004          /* piecewise DMLs or fetch */
#define OCI_BIND_SOFT         0x00000040              /* soft bind or define */
#define OCI_DEFINE_SOFT       0x00000080              /* soft bind or define */

/*----------------------- Execution Modes -----------------------------------*/

#define OCI_BATCH_MODE             0x00000001 /* batch the oci stmt for exec */
#define OCI_STMT_SCROLLABLE_READONLY \
                                   0x00000008 /* if result set is scrollable */
#define OCI_DESCRIBE_ONLY          0x00000010 /* only describe the statement */
#define OCI_BATCH_ERRORS           0x00000080  /* batch errors in array dmls */
#define OCI_PARSE_ONLY             0x00000100    /* only parse the statement */

/*-----------------------------  Various Modes ------------------------------*/
#define OCI_DEFAULT         0x00000000
#define OCI_THREADED        0x00000001      /* appl. in threaded environment */
#define OCI_OBJECT          0x00000002  /* application in object environment */
#define OCI_EVENTS          0x00000004  /* application is enabled for events */
#define OCI_NO_MUTEX        0x00000080  /* environment handle not protected by
                                           a mutex internally - valid for the
                                           OCIEnvCreate/OCIEnvNlsCreate family */
#define OCI_THREADED_V2     0x00000800  /* application in threaded v2 environment */
#define OCI_UTF16           0x00004000        /* mode for all UTF16 metadata */
#define OCI_NCHAR_LITERAL_REPLACE_ON  0x00400000 /* nchar literal replace on */
#define OCI_NCHAR_LITERAL_REPLACE_OFF 0x00800000 /* nchar literal replace off*/

/*------------------------Authentication Modes-------------------------------*/
#define OCI_SYSDBA          0x00000002           /* for SYSDBA authorization */
#define OCI_SYSOPER         0x00000004          /* for SYSOPER authorization */
#define OCI_PRELIM_AUTH     0x00000008      /* for preliminary authorization */
#define OCI_STMT_CACHE      0x00000040            /* enable OCI Stmt Caching */

/*------------------------ Transaction Start Flags --------------------------*/

#define OCI_TRANS_NEW          0x00000001 /* starts a new transaction branch */
#define OCI_TRANS_JOIN         0x00000002    /* join an existing transaction */
#define OCI_TRANS_RESUME       0x00000004         /* resume this transaction */
#define OCI_TRANS_STARTMASK    0x000000ff

#define OCI_TRANS_READONLY     0x00000100   /* starts a readonly transaction */
#define OCI_TRANS_READWRITE    0x00000200 /* starts a read-write transaction */
#define OCI_TRANS_SERIALIZABLE 0x00000400

/* starts a serializable transaction */
#define OCI_TRANS_ISOLMASK     0x0000ff00

#define OCI_TRANS_LOOSE        0x00010000        /* a loosely coupled branch */
#define OCI_TRANS_TIGHT        0x00020000        /* a tightly coupled branch */
#define OCI_TRANS_TYPEMASK     0x000f0000

#define OCI_TRANS_NOMIGRATE    0x00100000      /* non migratable transaction */
#define OCI_TRANS_SEPARABLE    0x00200000  /* separable transaction (8.1.6+) */
#define OCI_TRANS_OTSRESUME    0x00400000      /* OTS resuming a transaction */

/*------------------------ Transaction End Flags ----------------------------*/

#define OCI_TRANS_TWOPHASE      0x01000000           /* use two phase commit */
#define OCI_TRANS_WRITEBATCH    0x00000001  /* force cmt-redo for local txns */
#define OCI_TRANS_WRITEIMMED    0x00000002              /* no force cmt-redo */
#define OCI_TRANS_WRITEWAIT     0x00000004               /* no sync cmt-redo */
#define OCI_TRANS_WRITENOWAIT   0x00000008   /* sync cmt-redo for local txns */

/*------------------------Describe Handle Parameter Attributes --------------*/

#define OCI_ATTR_DATA_SIZE      1                /* maximum size of the data */
#define OCI_ATTR_DATA_TYPE      2     /* the SQL type of the column/argument */
#define OCI_ATTR_DISP_SIZE      3                        /* the display size */
#define OCI_ATTR_NAME           4         /* the name of the column/argument */
#define OCI_ATTR_PRECISION      5                /* precision if number type */
#define OCI_ATTR_SCALE          6                    /* scale if number type */
#define OCI_ATTR_IS_NULL        7                            /* is it null ? */
#define OCI_ATTR_TYPE_NAME      8             /* name of the named data type */
#define OCI_ATTR_SCHEMA_NAME    9                         /* the schema name */
#define OCI_ATTR_SUB_NAME       10      /* type name if package private type */
#define OCI_ATTR_PACKAGE_NAME   12           /* package name of package type */

#define OCI_ATTR_JSON_COL            534          /* is the column JSON data */
#define OCI_ATTR_JSON_DOM_MUTABLE    609   /* is the JSON DOM mutable */
#define OCI_ATTR_HAS_JSON_SCHEMA     642   /* column has a JSON schema constraint */

/* OCIJsonSchemaValidate error-reporting modes */
#define OCI_JSON_SCHEMA_ERROR_NONE    0    /* No error messages requested  */
#define OCI_JSON_SCHEMA_ERROR_SIMPLE  1    /* Simplest, boolean field only */
#define OCI_JSON_SCHEMA_ERROR_BASIC   2    /* Flat list of error output units */

#define OCI_JSON_TEXT_ENV_NLS 0x00010000 /* Output text in envh's csid */

/*------------------------Other Constants------------------------------------*/

#define OCI_ERROR_MAXMSG_SIZE   1024         /* max size of an error message */
#define OCI_LOBMAXSIZE          MINUB4MAXVAL        /* maximum lob data size */
#define OCI_ROWID_LEN           23

/*---------------------OCIStmtPrepare2 Modes---------------------------------*/
#define OCI_PREP2_CACHE_SEARCHONLY    0x0010                  /* ONly Search */
#define OCI_PREP2_GET_PLSQL_WARNINGS  0x0020         /* Get PL/SQL warnings  */
#define OCI_PREP2_RESERVED_1          0x0040                     /* reserved */
#define OCI_PREP2_RESERVED_2          0x0080                     /* reserved */
#define OCI_PREP2_RESERVED_3          0x0100                     /* reserved */
#define OCI_PREP2_RESERVED_4          0x0200                     /* reserved */
#define OCI_PREP2_IMPL_RESULTS_CLIENT 0x0400  /* client for implicit results */
#define OCI_PREP2_RESERVED_5          0x0800                     /* reserved */
#define OCI_PREP2_RESERVED_6          0x1000                     /* reserved */
#define OCI_PREP2_GET_SQL_ID          0x2000  /* Get SQL_ID for the SQL stmt */
#define OCI_PREP2_RESERVED_7          0x4000                     /* reserved */
#define OCI_PREP2_RESERVED_8          0x8000                     /* reserved */
#define OCI_PREP2_RESERVED_9          0x10000                    /* reserved */

/*---------------------OCIStmtRelease Modes----------------------------------*/
#define OCI_STRLS_CACHE_DELETE   0x0010                 /* Delete from Cache */

/*-----------------------Handle Definitions----------------------------------*/
typedef struct OCIEnv OCIEnv;                      /* OCI environment handle */
typedef struct OCIError OCIError;                        /* OCI error handle */
typedef struct OCISvcCtx OCISvcCtx;                    /* OCI service handle */
typedef struct OCIStmt OCIStmt;                      /* OCI statement handle */
typedef struct OCIBind OCIBind;                           /* OCI bind handle */
typedef struct OCIDefine OCIDefine;                     /* OCI Define handle */
typedef struct OCIDescribe OCIDescribe;               /* OCI Describe handle */
typedef struct OCIServer OCIServer;                     /* OCI Server handle */
typedef struct OCISession OCISession;           /* OCI Authentication handle */
typedef struct OCIComplexObject OCIComplexObject;          /* OCI COR handle */
typedef struct OCITrans OCITrans;                  /* OCI Transaction handle */
typedef struct OCISecurity OCISecurity;               /* OCI Security handle */
typedef struct OCISubscription OCISubscription;       /* subscription handle */

typedef struct OCICPool OCICPool;                  /* connection pool handle */
typedef struct OCISPool OCISPool;                     /* session pool handle */
typedef struct OCIAuthInfo OCIAuthInfo;                       /* auth handle */
typedef struct OCIAdmin OCIAdmin;                            /* admin handle */
typedef struct OCIEvent OCIEvent;                         /* HA event handle */

typedef struct OCIDirPathCtx OCIDirPathCtx;                    /* DP context */
typedef struct OCIDirPathColArray OCIDirPathColArray;     /* DP column array */
typedef struct OCIDirPathStream OCIDirPathStream;               /* DP stream */

typedef struct OCIAQEnqOptions OCIAQEnqOptions;    /* AQ Enqueue Options hdl */
typedef struct OCIAQDeqOptions OCIAQDeqOptions;    /* AQ Dequeue Options hdl */
typedef struct OCIAQMsgProperties OCIAQMsgProperties;  /* AQ Mesg Properties */
typedef struct OCIAQAgent OCIAQAgent;                 /* AQ Agent descriptor */
typedef struct OCIAQNfyDescriptor OCIAQNfyDescriptor;   /* AQ Nfy descriptor */
typedef struct OCIAQSignature OCIAQSignature;                /* AQ Signature */
typedef struct OCIAQListenOpts OCIAQListenOpts;         /* AQ listen options */
typedef struct OCIAQLisMsgProps OCIAQLisMsgProps;     /* AQ listen msg props */

/*---------------------------------------------------------------------------*/
/* OCI SODA Handles */
typedef struct OCISodaColl OCISodaColl;        /* OCI SODA collection handle */
typedef struct OCISodaDoc OCISodaDoc;            /* OCI SODA document handle */
typedef struct OCISodaDocCursor OCISodaDocCursor;/* OCI SODA document cursor */
typedef struct OCISodaOperationOptions OCISodaOperationOptions;
                                               /* OCI SODA operation options */
typedef struct OCISodaOutputOptions OCISodaOutputOptions;
                                                  /* OCI SODA output options */
typedef struct OCISodaMetadata OCISodaMetadata;
                                        /* OCI SODA metadata of a collection */
typedef struct OCISodaCollCursor OCISodaCollCursor;
                                               /* OCI SODA collection cursor */

typedef struct OCIJson OCIJson;                            /* OCI JSON desc */

typedef struct OCIShardingKey OCIShardingKey; /* sharding key descriptor */
typedef struct OCIShardInst    OCIShardInst;   /* shard instance descriptor */

#ifndef JSONDOM_H
#include "jsondom.h"
#endif

/*---------------------------------------------------------------------------*/
/*------------------------- OCISessionPoolCreate Modes ----------------------*/

#define OCI_SPC_REINITIALIZE 0x0001   /* Reinitialize the session pool */
#define OCI_SPC_HOMOGENEOUS  0x0002   /* Session pool is homogeneneous */
#define OCI_SPC_STMTCACHE    0x0004   /* Session pool has stmt cache */

/*---------------------------------------------------------------------------*/
/*--------------------------- OCISessionGet Modes ---------------------------*/

#define OCI_SESSGET_SPOOL      0x0001     /* SessionGet called in SPOOL mode */
#define OCI_SESSGET_CPOOL      OCI_CPOOL  /* SessionGet called in CPOOL mode */
#define OCI_SESSGET_STMTCACHE  0x0004                 /* Use statement cache */
#define OCI_SESSGET_CREDPROXY  0x0008     /* SessionGet called in proxy mode */
#define OCI_SESSGET_CREDEXT    0x0010
#define OCI_SESSGET_SPOOL_MATCHANY 0x0020
#define OCI_SESSGET_SYSDBA     0x0100    /* SessionGet with SYSDBA privileges */
#define OCI_SESSGET_MULTIPROPERTY_TAG 0x0400           /* multi property tag */
#define OCI_SESSGET_CUSTOM_POOL       0x0800             /* Custom Pool Mode */

/*---------------------------------------------------------------------------*/
/*------------------------ATTR Values for Session Pool-----------------------*/
/* Attribute values for OCI_ATTR_SPOOL_GETMODE */
#define OCI_SPOOL_ATTRVAL_WAIT     0         /* block till you get a session */
#define OCI_SPOOL_ATTRVAL_NOWAIT   1    /* error out if no session available */
#define OCI_SPOOL_ATTRVAL_FORCEGET 2  /* get session even if max is exceeded */

/*---------------------------------------------------------------------------*/
/*--------------------------- OCISessionRelease Modes -----------------------*/

#define OCI_SESSRLS_DROPSESS 0x0001                    /* Drop the Session */
#define OCI_SESSRLS_RETAG    0x0002                   /* Retag the session */

/*---------------------------------------------------------------------------*/
/*----------------------- OCISessionPoolDestroy Modes -----------------------*/

#define OCI_SPD_FORCE        0x0001       /* Force the sessions to terminate.
                                             Even if there are some busy
                                             sessions close them */

/*------------------------ Fail Over Events ---------------------------------*/
#define OCI_FO_END          0x00000001
#define OCI_FO_ABORT        0x00000002
#define OCI_FO_REAUTH       0x00000004
#define OCI_FO_BEGIN        0x00000008
#define OCI_FO_ERROR        0x00000010
/*---------------------------------------------------------------------------*/

/*------------------------ Fail Over Callback Return Codes ------------------*/
#define OCI_FO_RETRY        25410
/*---------------------------------------------------------------------------*/

/*------------------------- Fail Over Types ---------------------------------*/
#define OCI_FO_NONE           0x00000001
#define OCI_FO_SESSION        0x00000002
#define OCI_FO_SELECT         0x00000004
#define OCI_FO_TXNAL          0x00000008

/*--------------------------Failover Callback Structure ---------------------*/
typedef sb4 (*OCICallbackFailover)(dvoid *svcctx, dvoid *envctx,
                                   dvoid *fo_ctx, ub4 fo_type,
                                   ub4 fo_event);

typedef struct
{
  OCICallbackFailover callback_function;
  dvoid *fo_ctx;
}
OCIFocbkStruct;

/*--------------------- OCI Thread Object Definitions------------------------*/

/* OCIThread Context */
typedef struct OCIThreadContext OCIThreadContext;

/* OCIThread Mutual Exclusion Lock */
typedef struct OCIThreadMutex OCIThreadMutex;

/* OCIThread Key for Thread-Specific Data */
typedef struct OCIThreadKey OCIThreadKey;

/* OCIThread Thread ID */
typedef struct OCIThreadId OCIThreadId;

/* OCIThread Thread Handle */
typedef struct OCIThreadHandle OCIThreadHandle;

/*--------------------- OCI Collection Object Definitions--------------------*/

/* OCIColl - generic collection type */
typedef struct OCIColl OCIColl;

/* OCIArray - varray collection type */
typedef OCIColl OCIArray;

/* OCITable - nested table collection type */
typedef OCIColl OCITable;

/* OCIIter - collection iterator */
typedef struct OCIIter OCIIter;

/*-----------------------Descriptor Definitions------------------------------*/

typedef struct OCISnapshot OCISnapshot;           /* OCI snapshot descriptor */
typedef struct OCIResult OCIResult;             /* OCI Result Set Descriptor */
typedef struct OCILobLocator OCILobLocator;    /* OCI Lob Locator descriptor */
typedef struct OCIParam OCIParam;                /* OCI PARameter descriptor */
typedef struct OCIDateTime OCIDateTime;           /* OCI DateTime descriptor */
typedef struct OCIInterval OCIInterval;           /* OCI Interval descriptor */
typedef struct OCIRowid OCIRowid;                    /* OCI ROWID descriptor */
typedef struct OCIVector OCIVector;                 /* OCI VECTOR Descriptor */

/*----------------------------- OBJECT FREE OPTION --------------------------*/

#define OCI_OBJECTFREE_FORCE      (ub2)0x0001
#define OCI_OBJECTFREE_NONULL     (ub2)0x0002

/*-------------------------- OCINumber --------------------------------------*/

#define OCI_NUMBER_UNSIGNED 0                        /* Unsigned type -- ubX */
#define OCI_NUMBER_SIGNED   2                          /* Signed type -- sbX */
#define OCI_NUMBER_SIZE     22

struct OCINumber
{
    ub1 OCINumberPart[OCI_NUMBER_SIZE];
};

/*-----------------------Objects Definitions---------------------------------*/

typedef struct OCIString OCIString;
typedef struct OCIRaw OCIRaw;
typedef struct OCIType OCIType;
typedef struct OCINumber OCINumber;
typedef struct OCIRef OCIRef;

/*--------------------------- OBJECT INDICATOR ------------------------------*/

typedef sb2 OCIInd;

/*
 * OCIInd -- a variable of this type contains (null) indicator information
 */

#define OCI_IND_NOTNULL (OCIInd)0                                /* not NULL */
#define OCI_IND_NULL (OCIInd)(-1)                                    /* NULL */
#define OCI_IND_BADNULL (OCIInd)(-2)                             /* BAD NULL */
#define OCI_IND_NOTNULLABLE (OCIInd)(-3)                     /* not NULLable */

/*-------------------------Object Ptr Types----------------------------------*/
#define OCI_OTYPE_NAME 1                                      /* object name */
#define OCI_OTYPE_REF  2                                       /* REF to TDO */
#define OCI_OTYPE_PTR  3                                       /* PTR to TDO */

/*------------------------ Lob-specific Definitions -------------------------*/

typedef ub4 OCILobOffset;
typedef ub4 OCILobLength;

/*----------------------------Piece Definitions------------------------------*/

#define OCI_ONE_PIECE 0                                         /* one piece */
#define OCI_FIRST_PIECE 1                                 /* the first piece */
#define OCI_NEXT_PIECE 2                          /* the next of many pieces */
#define OCI_LAST_PIECE 3                                   /* the last piece */

/*----------------------- GET OPTIONS FOR TDO  ------------------------------*/

enum OCITypeGetOpt
{
    OCI_TYPEGET_HEADER, /* load only the header portion of the TDO           */
    OCI_TYPEGET_ALL     /* load all attribute and method descriptors as well */
};
typedef enum OCITypeGetOpt OCITypeGetOpt;

/*--------------------------- OBJECT PIN OPTION -----------------------------*/

enum OCIPinOpt
{
    /* 0 = uninitialized */
    OCI_PIN_DEFAULT = 1,                               /* default pin option */
    OCI_PIN_ANY     = 3,                       /* pin any copy of the object */
    OCI_PIN_RECENT  = 4,                    /* pin recent copy of the object */
    OCI_PIN_LATEST  = 5                     /* pin latest copy of the object */
};
typedef enum OCIPinOpt OCIPinOpt;

/*--------------------------- OBJECT LOCK OPTION ----------------------------*/

enum OCILockOpt
{
    /* 0 = uninitialized */
    OCI_LOCK_NONE     = 1,                         /* null (same as no lock) */
    OCI_LOCK_X        = 2,                                 /* exclusive lock */
    OCI_LOCK_X_NOWAIT = 3                    /* exclusive lock, do not wait  */
};
typedef enum OCILockOpt OCILockOpt;

/*------------------------- OBJECT MODIFYING OPTION -------------------------*/

enum OCIMarkOpt
{
    /* 0 = uninitialized */
    OCI_MARK_DEFAULT = 1,             /* default (the same as OCI_MARK_NONE) */
    OCI_MARK_NONE    = OCI_MARK_DEFAULT,     /* object has not been modified */
    OCI_MARK_UPDATE                               /* object is to be updated */
};
typedef enum OCIMarkOpt OCIMarkOpt;

/*------------------------------ TYPE CODE ----------------------------------*/

/* The OCITypeCode type is interchangeable with the existing SQLT type
   which is a ub2 */
typedef ub2 OCITypeCode;

/*---------------------------  ORACLE DATE TYPE  ----------------------------*/

struct OCITime
{
    ub1 OCITimeHH;                        /* hours; range is 0 <= hours <=23 */
    ub1 OCITimeMI;                   /* minutes; range is 0 <= minutes <= 59 */
    ub1 OCITimeSS;                   /* seconds; range is 0 <= seconds <= 59 */
};
typedef struct OCITime OCITime;

struct OCIDate
{
    sb2     OCIDateYYYY;   /* gregorian year; range is -4712 <= year <= 9999 */
    ub1     OCIDateMM;                    /* month; range is 1 <= month < 12 */
    ub1     OCIDateDD;                       /* day; range is 1 <= day <= 31 */
    OCITime OCIDateTime;                                             /* time */
};
typedef struct OCIDate OCIDate;

/*-------------------------- OBJECT Duration --------------------------------*/

typedef ub2 OCIDuration;

#define  OCI_DURATION_BEGIN (OCIDuration)10

/* beginning sequence of duration */
#define  OCI_DURATION_NULL (OCIDuration)(OCI_DURATION_BEGIN-1)

/* null duration */
#define  OCI_DURATION_DEFAULT (OCIDuration)(OCI_DURATION_BEGIN-2) /* default */
#define  OCI_DURATION_NEXT (OCIDuration)(OCI_DURATION_BEGIN-3)

/* next special duration */
#define  OCI_DURATION_SESSION (OCIDuration)(OCI_DURATION_BEGIN)

/* the end of user session */
#define  OCI_DURATION_TRANS (OCIDuration)(OCI_DURATION_BEGIN+1)

/* the end of user transaction */

/*-------------------------Object Ptr Types----------------------------------*/
#define OCI_OTYPE_NAME 1                                      /* object name */

/*--------------------------- OCI Parameter Types ---------------------------*/
#define OCI_PTYPE_UNK                 0                         /* unknown   */
#define OCI_PTYPE_TABLE               1                         /* table     */
#define OCI_PTYPE_VIEW                2                         /* view      */
#define OCI_PTYPE_PROC                3                         /* procedure */
#define OCI_PTYPE_FUNC                4                         /* function  */
#define OCI_PTYPE_PKG                 5                         /* package   */
#define OCI_PTYPE_TYPE                6                 /* user-defined type */
#define OCI_PTYPE_SYN                 7                         /* synonym   */
#define OCI_PTYPE_SEQ                 8                         /* sequence  */
#define OCI_PTYPE_COL                 9                         /* column    */
#define OCI_PTYPE_ARG                 10                        /* argument  */
#define OCI_PTYPE_LIST                11                        /* list      */
#define OCI_PTYPE_TYPE_ATTR           12    /* user-defined type's attribute */
#define OCI_PTYPE_TYPE_COLL           13        /* collection type's element */
#define OCI_PTYPE_TYPE_METHOD         14       /* user-defined type's method */
#define OCI_PTYPE_TYPE_ARG            15   /* user-defined type method's arg */
#define OCI_PTYPE_TYPE_RESULT         16 /* user-defined type method's result */
#define OCI_PTYPE_SCHEMA              17                           /* schema */
#define OCI_PTYPE_DATABASE            18                         /* database */
#define OCI_PTYPE_RULE                19                             /* rule */
#define OCI_PTYPE_RULE_SET            20                         /* rule set */
#define OCI_PTYPE_EVALUATION_CONTEXT  21               /* evaluation context */
#define OCI_PTYPE_TABLE_ALIAS         22                      /* table alias */
#define OCI_PTYPE_VARIABLE_TYPE       23                    /* variable type */
#define OCI_PTYPE_NAME_VALUE          24                  /* name value pair */

/*------------------------------ TYPE CODE ----------------------------------*/


#define OCI_TYPECODE_VARRAY         247      /* SQL VARRAY  OTS PAGED VARRAY */
#define OCI_TYPECODE_TABLE          248           /* SQL TABLE  OTS MULTISET */
#define OCI_TYPECODE_ITABLE         251               /* PLSQL indexed table */

/* index-by table (associative array) key types, OCI 23ai+ */

#define OCIKeyType                  ub2                          /* OCIKeyType */
#define OCI_KEYTYPE_STRING          1                /* index by string */
#define OCI_KEYTYPE_SB4             2                /* index by signed int32 */
#define OCI_TYPECODE_PLS_INTEGER    266         /* type code for PLS_INTEGER */

/*------------------------Piece Information----------------------------------*/
#define OCI_PARAM_IN 0x01                                    /* in parameter */
#define OCI_PARAM_OUT 0x02                                  /* out parameter */

/*----------------------- OBJECT PROPERTY ID -------------------------------*/

typedef ub1 OCIObjectPropId;
#define OCI_OBJECTPROP_LIFETIME 1       /* persistent or transient or value */
#define OCI_OBJECTPROP_SCHEMA 2   /* schema name of table containing object */
#define OCI_OBJECTPROP_TABLE 3     /* table name of table containing object */
#define OCI_OBJECTPROP_PIN_DURATION 4             /* pin duration of object */
#define OCI_OBJECTPROP_ALLOC_DURATION 5         /* alloc duration of object */
#define OCI_OBJECTPROP_LOCK 6                      /* lock status of object */
#define OCI_OBJECTPROP_MARKSTATUS 7                /* mark status of object */
#define OCI_OBJECTPROP_VIEW 8            /* is object a view object or not? */

/*----------------------- OBJECT LIFETIME ----------------------------------*/

enum OCIObjectLifetime
{
    /* 0 = uninitialized */
    OCI_OBJECT_PERSISTENT = 1,                         /* persistent object */
    OCI_OBJECT_TRANSIENT,                               /* transient object */
    OCI_OBJECT_VALUE                                        /* value object */
};
typedef enum OCIObjectLifetime OCIObjectLifetime;

/*----------------------- OBJECT MARK STATUS -------------------------------*/

typedef uword OCIObjectMarkStatus;
#define OCI_OBJECT_NEW     0x0001                             /* new object */
#define OCI_OBJECT_DELETED 0x0002                  /* object marked deleted */
#define OCI_OBJECT_UPDATED 0x0004                  /* object marked updated */

/*----- values for cflg argument to OCIDirpathColArrayEntrySet --------------*/

#define OCI_DIRPATH_COL_COMPLETE 0                /* column data is complete */
#define OCI_DIRPATH_COL_NULL     1                         /* column is null */
#define OCI_DIRPATH_COL_PARTIAL  2                 /* column data is partial */
#define OCI_DIRPATH_COL_ERROR    3               /* column error, ignore row */

/*----- values for action parameter to OCIDirPathDataSave -------------------*/
#define OCI_DIRPATH_DATASAVE_SAVEONLY 0              /* data save point only */

/*------------- Supported Values for Direct Path Date cache -----------------*/
#define OCI_ATTR_DIRPATH_DCACHE_NUM         303        /* date cache entries */
#define OCI_ATTR_DIRPATH_DCACHE_SIZE        304          /* date cache limit */
#define OCI_ATTR_DIRPATH_DCACHE_MISSES      305         /* date cache misses */
#define OCI_ATTR_DIRPATH_DCACHE_HITS        306           /* date cache hits */
#define OCI_ATTR_DIRPATH_DCACHE_DISABLE     307 /* on set: disable datecache */

/*------------- Supported Values for Direct Path Stream Version -------------*/

#define OCI_ATTR_DIRPATH_NOLOG          79               /* nologging option */
#define OCI_ATTR_DIRPATH_PARALLEL       80     /* parallel (temp seg) option */

/*------------------------- Database Startup Flags --------------------------*/
#define OCI_DBSTARTUPFLAG_FORCE 0x00000001  /* Abort running instance, start */
#define OCI_DBSTARTUPFLAG_RESTRICT 0x00000002      /* Restrict access to DBA */

/*------------------------- Database Shutdown Modes -------------------------*/
#define OCI_DBSHUTDOWN_TRANSACTIONAL      1 /* Wait for all the transactions */
#define OCI_DBSHUTDOWN_TRANSACTIONAL_LOCAL 2  /* Wait for local transactions */
#define OCI_DBSHUTDOWN_IMMEDIATE           3      /* Terminate and roll back */
#define OCI_DBSHUTDOWN_ABORT              4 /* Terminate and don't roll back */
#define OCI_DBSHUTDOWN_FINAL              5              /* Orderly shutdown */

/*---------------------------OCIPasswordChange-------------------------------*/
#define OCI_AUTH         0x08        /* Change the password but do not login */

/* ------------- DB Change Notification reg handle attributes ---------------*/
#define OCI_ATTR_CHNF_TABLENAMES          401     /* out: array of table names
                                                   *    */
#define OCI_ATTR_CHNF_ROWIDS              402     /* in: rowids needed */
#define OCI_ATTR_CHNF_OPERATIONS          403  /* in: notification operation
                                                *filter*/
#define OCI_ATTR_CHNF_CHANGELAG           404  /* txn lag between notifications
                                                * */

/* DB Change: Notification Descriptor attributes -----------------------*/
#define OCI_ATTR_CHDES_DBNAME            405    /* source database    */
#define OCI_ATTR_CHDES_NFYTYPE           406    /* notification type flags */
#define OCI_ATTR_CHDES_XID               407    /* XID  of the transaction */
#define OCI_ATTR_CHDES_TABLE_CHANGES     408    /* array of table chg
                                                 *descriptors */

#define OCI_ATTR_CHDES_TABLE_NAME        409    /* table name */
#define OCI_ATTR_CHDES_TABLE_OPFLAGS     410    /* table operation flags */
#define OCI_ATTR_CHDES_TABLE_ROW_CHANGES 411   /* array of changed rows   */
#define OCI_ATTR_CHDES_ROW_ROWID         412   /* rowid of changed row    */
#define OCI_ATTR_CHDES_ROW_OPFLAGS       413   /* row operation flags     */

/* Statement handle attribute for db change notification */
#define OCI_ATTR_CHNF_REGHANDLE          414   /* IN: subscription handle  */

/* DB Change: Event types ---------------*/
#define OCI_EVENT_NONE 0x0                      /* None */
#define OCI_EVENT_STARTUP 0x1                   /* Startup database */
#define OCI_EVENT_SHUTDOWN 0x2                  /* Shutdown database */
#define OCI_EVENT_SHUTDOWN_ANY 0x3              /* Startup instance */
#define OCI_EVENT_DROP_DB 0x4                   /* Drop database    */
#define OCI_EVENT_DEREG 0x5                     /* Subscription deregistered */
#define OCI_EVENT_OBJCHANGE 0x6                 /* Object change notification */

/* DB Change: Operation types -----------*/
#define OCI_OPCODE_ALLROWS 0x1                 /* all rows invalidated  */
#define OCI_OPCODE_ALLOPS 0x0                  /* interested in all operations
                                                **/
#define OCI_OPCODE_INSERT 0x2                 /*  INSERT */
#define OCI_OPCODE_UPDATE 0x4                 /*  UPDATE */
#define OCI_OPCODE_DELETE 0x8                 /* DELETE */
#define OCI_OPCODE_ALTER 0x10                 /* ALTER */
#define OCI_OPCODE_DROP 0x20                  /* DROP TABLE */
#define OCI_OPCODE_UNKNOWN 0x40               /* GENERIC/ UNKNOWN*/

/*------------------------- Supported Namespaces  ---------------------------*/
#define OCI_SUBSCR_NAMESPACE_ANONYMOUS   0            /* Anonymous Namespace */
#define OCI_SUBSCR_NAMESPACE_AQ          1                /* Advanced Queues */
#define OCI_SUBSCR_NAMESPACE_DBCHANGE    2            /* change notification */
#define OCI_SUBSCR_NAMESPACE_MAX         3          /* Max Name Space Number */



/* -------------------- HA Event Handle Attributes values------------------- */
#define OCI_EVENTTYPE_HA            0  /* valid value for OCI_ATTR_EVENTTYPE */

/* valid values for OCI_ATTR_HA_SOURCE */
#define OCI_HA_SOURCE_INSTANCE            0 
#define OCI_HA_SOURCE_DATABASE            1
#define OCI_HA_SOURCE_NODE                2
#define OCI_HA_SOURCE_SERVICE             3
#define OCI_HA_SOURCE_SERVICE_MEMBER      4
#define OCI_HA_SOURCE_ASM_INSTANCE        5
#define OCI_HA_SOURCE_SERVICE_PRECONNECT  6

#define OCI_HA_STATUS_DOWN          0 /* valid values for OCI_ATTR_HA_STATUS */
#define OCI_HA_STATUS_UP            1

/*------------- Supported Values for protocol for recipient -----------------*/
#define OCI_SUBSCR_PROTO_OCI                0                         /* oci */
#define OCI_SUBSCR_PROTO_MAIL               1                        /* mail */
#define OCI_SUBSCR_PROTO_SERVER             2                      /* server */
#define OCI_SUBSCR_PROTO_HTTP               3                        /* http */
#define OCI_SUBSCR_PROTO_MAX                4       /* max current protocols */

/*------------- Supported Values for presentation for recipient -------------*/
#define OCI_SUBSCR_PRES_DEFAULT             0                     /* default */
#define OCI_SUBSCR_PRES_XML                 1                         /* xml */
#define OCI_SUBSCR_PRES_MAX                 2   /* max current presentations */


/* -------------------------- Implicit Result types ------------------------ */
#define OCI_RESULT_TYPE_SELECT              1

/*-------------- Flags corresponding to the column properties----------------*/
#define OCI_ATTR_COL_PROPERTY_IS_IDENTITY           0x0000000000000001 
#define OCI_ATTR_COL_PROPERTY_IS_GEN_ALWAYS         0x0000000000000002 
#define OCI_ATTR_COL_PROPERTY_IS_GEN_BY_DEF_ON_NULL 0x0000000000000004 
#define OCI_ATTR_COL_PROPERTY_IS_LPART              0x0000000000000008 
#define OCI_ATTR_COL_PROPERTY_IS_CONID              0x0000000000000010 

/*-------------- Flags coresponding to the vector column properties ---------*/
#define OCI_ATTR_VECTOR_COL_PROPERTY_IS_FLEX        0x01
#define OCI_ATTR_VECTOR_COL_PROPERTY_IS_SPARSE      0x02

/*-------------- storage type coresponding to the vector column  ------------*/
#define OCI_ATTR_VECTOR_FORMAT_FLEX         0
#define OCI_ATTR_VECTOR_FORMAT_FLOAT16      1
#define OCI_ATTR_VECTOR_FORMAT_FLOAT32      2
#define OCI_ATTR_VECTOR_FORMAT_FLOAT64      3
#define OCI_ATTR_VECTOR_FORMAT_INT8         4
#define OCI_ATTR_VECTOR_FORMAT_BINARY       5

/*-------------- mode flag for OCIVector sparse APIs (Oracle 23.7) ----------*/
#define OCI_VECTOR_SPARSE_CONTIGUOUS        0x01

/*-----------------Macros to get the various version number components------ */

#define OCI_SERVER_RELEASE_REL(v) ((sword)(((v) >> 24) & 0x000000FF))
 /* old: version number */
/* new: feature release */
#define OCI_SERVER_RELEASE_REL_UPD(v)\
  ((OCI_SERVER_RELEASE_REL(v) < 18)? \
   ((sword)(((v) >> 20) & 0x0000000F)):\
   ((sword)(((v) >> 16) & 0x000000FF)))               /* old: release number */
                                                      /* new: release update */

#define OCI_SERVER_RELEASE_REL_UPD_REV(v)\
  ((OCI_SERVER_RELEASE_REL(v) < 18)? \
   ((sword)(((v) >> 12) & 0x000000FF)):\
   ((sword)(((v) >> 12) & 0x0000000F)))
                                                       /* old: update number */
                                             /* new: release update revision */

#define OCI_SERVER_RELEASE_REL_UPD_INC(v)\
  ((OCI_SERVER_RELEASE_REL(v) < 18)? \
   ((sword)(((v) >> 8) & 0x0000000F)):\
   ((sword)(((v) >> 4) & 0x0000000FF)))
                                              /* old: porting release number */
                                            /* new: release update increment */

#define OCI_SERVER_RELEASE_EXT(v)\
  ((OCI_SERVER_RELEASE_REL(v) < 18)? \
   ((sword)(((v) >> 0) & 0x000000FF)):\
   ((sword)(((v) >> 0) & 0x0000000F)))    
                                               /* old: porting update number */
                                                           /* new: extension */


/*--------------------- NLS service type and constance ----------------------*/
#define OCI_NLS_DAYNAME1      1                    /* Native name for Monday */
#define OCI_NLS_DAYNAME2      2                   /* Native name for Tuesday */
#define OCI_NLS_DAYNAME3      3                 /* Native name for Wednesday */
#define OCI_NLS_DAYNAME4      4                  /* Native name for Thursday */
#define OCI_NLS_DAYNAME5      5                    /* Native name for Friday */
#define OCI_NLS_DAYNAME6      6              /* Native name for for Saturday */
#define OCI_NLS_DAYNAME7      7                /* Native name for for Sunday */
#define OCI_NLS_ABDAYNAME1    8        /* Native abbreviated name for Monday */
#define OCI_NLS_ABDAYNAME2    9       /* Native abbreviated name for Tuesday */
#define OCI_NLS_ABDAYNAME3    10    /* Native abbreviated name for Wednesday */
#define OCI_NLS_ABDAYNAME4    11     /* Native abbreviated name for Thursday */
#define OCI_NLS_ABDAYNAME5    12       /* Native abbreviated name for Friday */
#define OCI_NLS_ABDAYNAME6    13 /* Native abbreviated name for for Saturday */
#define OCI_NLS_ABDAYNAME7    14   /* Native abbreviated name for for Sunday */
#define OCI_NLS_MONTHNAME1    15                  /* Native name for January */
#define OCI_NLS_MONTHNAME2    16                 /* Native name for February */
#define OCI_NLS_MONTHNAME3    17                    /* Native name for March */
#define OCI_NLS_MONTHNAME4    18                    /* Native name for April */
#define OCI_NLS_MONTHNAME5    19                      /* Native name for May */
#define OCI_NLS_MONTHNAME6    20                     /* Native name for June */
#define OCI_NLS_MONTHNAME7    21                     /* Native name for July */
#define OCI_NLS_MONTHNAME8    22                   /* Native name for August */
#define OCI_NLS_MONTHNAME9    23                /* Native name for September */
#define OCI_NLS_MONTHNAME10   24                  /* Native name for October */
#define OCI_NLS_MONTHNAME11   25                 /* Native name for November */
#define OCI_NLS_MONTHNAME12   26                 /* Native name for December */
#define OCI_NLS_ABMONTHNAME1  27      /* Native abbreviated name for January */
#define OCI_NLS_ABMONTHNAME2  28     /* Native abbreviated name for February */
#define OCI_NLS_ABMONTHNAME3  29        /* Native abbreviated name for March */
#define OCI_NLS_ABMONTHNAME4  30        /* Native abbreviated name for April */
#define OCI_NLS_ABMONTHNAME5  31          /* Native abbreviated name for May */
#define OCI_NLS_ABMONTHNAME6  32         /* Native abbreviated name for June */
#define OCI_NLS_ABMONTHNAME7  33         /* Native abbreviated name for July */
#define OCI_NLS_ABMONTHNAME8  34       /* Native abbreviated name for August */
#define OCI_NLS_ABMONTHNAME9  35    /* Native abbreviated name for September */
#define OCI_NLS_ABMONTHNAME10 36      /* Native abbreviated name for October */
#define OCI_NLS_ABMONTHNAME11 37     /* Native abbreviated name for November */
#define OCI_NLS_ABMONTHNAME12 38     /* Native abbreviated name for December */
#define OCI_NLS_YES           39   /* Native string for affirmative response */
#define OCI_NLS_NO            40                 /* Native negative response */
#define OCI_NLS_AM            41           /* Native equivalent string of AM */
#define OCI_NLS_PM            42           /* Native equivalent string of PM */
#define OCI_NLS_AD            43           /* Native equivalent string of AD */
#define OCI_NLS_BC            44           /* Native equivalent string of BC */
#define OCI_NLS_DECIMAL       45                        /* decimal character */
#define OCI_NLS_GROUP         46                          /* group separator */
#define OCI_NLS_DEBIT         47                   /* Native symbol of debit */
#define OCI_NLS_CREDIT        48                  /* Native sumbol of credit */
#define OCI_NLS_DATEFORMAT    49                       /* Oracle date format */
#define OCI_NLS_INT_CURRENCY  50            /* International currency symbol */
#define OCI_NLS_LOC_CURRENCY  51                   /* Locale currency symbol */
#define OCI_NLS_LANGUAGE      52                            /* Language name */
#define OCI_NLS_ABLANGUAGE    53           /* Abbreviation for language name */
#define OCI_NLS_TERRITORY     54                           /* Territory name */
#define OCI_NLS_CHARACTER_SET 55                       /* Character set name */
#define OCI_NLS_LINGUISTIC_NAME    56                     /* Linguistic name */
#define OCI_NLS_CALENDAR      57                            /* Calendar name */
#define OCI_NLS_DUAL_CURRENCY 78                     /* Dual currency symbol */
#define OCI_NLS_WRITINGDIR    79               /* Language writing direction */
#define OCI_NLS_ABTERRITORY   80                   /* Territory Abbreviation */
#define OCI_NLS_DDATEFORMAT   81               /* Oracle default date format */
#define OCI_NLS_DTIMEFORMAT   82               /* Oracle default time format */
#define OCI_NLS_SFDATEFORMAT  83       /* Local string formatted date format */
#define OCI_NLS_SFTIMEFORMAT  84       /* Local string formatted time format */
#define OCI_NLS_NUMGROUPING   85                   /* Number grouping fields */
#define OCI_NLS_LISTSEP       86                           /* List separator */
#define OCI_NLS_MONDECIMAL    87               /* Monetary decimal character */
#define OCI_NLS_MONGROUP      88                 /* Monetary group separator */
#define OCI_NLS_MONGROUPING   89                 /* Monetary grouping fields */
#define OCI_NLS_INT_CURRENCYSEP 90       /* International currency separator */
#define OCI_NLS_CHARSET_MAXBYTESZ 91     /* Maximum character byte size      */
#define OCI_NLS_CHARSET_FIXEDWIDTH 92    /* Fixed-width charset byte size    */
#define OCI_NLS_CHARSET_ID    93                         /* Character set id */
#define OCI_NLS_NCHARSET_ID   94                        /* NCharacter set id */


#define OCI_NLS_MAXBUFSZ   100 /* Max buffer size may need for OCINlsGetInfo */

/*---------------------------------------------------------------------------*/
/*------------------------------ OCI Sharding -------------------------------*/
/*---------------------------------------------------------------------------*/

#define OCI_DTYPE_SHARDING_KEY  83     /* Sharding/Super Sharding Key Descriptor */
#define OCI_DTYPE_SHARD_INST    84              /* Shard Instance Descriptor */

#define OCI_ATTR_SHARDING_KEY        496      /* Sharding Key (OCIShardingKey *) */
                                            /* attribute of OCIAuth/OCISvcCtx */
#define OCI_ATTR_SUPER_SHARDING_KEY  497  /* Super Sharding Key (OCIShardingKey *) */
                                            /* attribute of OCIAuth/OCISvcCtx */
#define OCI_ATTR_SHARDING_KEY_B64    498     /* Base64 Sharding Key: read only */
                                                   /* attribute of OCIShardingKey */

typedef struct OCIShardingKey   OCIShardingKey;
typedef struct OCIShardInst     OCIShardInst;

#endif /* OCILIB_OCI_DEFS_H_INCLUDED */

