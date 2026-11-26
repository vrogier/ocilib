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

#include "queue.h"

#include "macros.h"
#include "statement.h"

static OCI_UInt32 DeliveryModeValues[] =
{
    OCI_APM_BUFFERED,
    OCI_APM_PERSISTENT,
    OCI_APM_ALL
};

static OCI_UInt32 GroupingModeValues[] =
{
    OCI_AGM_NONE,
    OCI_AGM_TRANSACTIONNAL
};

static OCI_UInt32 QueueTypeValues[] =
{
    OCI_AQT_NORMAL,
    OCI_AQT_EXCEPTION,
    OCI_AQT_NON_PERSISTENT
};

/* --------------------------------------------------------------------------------------------- *
   OcilibQueueCreate
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibQueueCreate
(
    OCI_Connection *con,
    const OCI_Char    *queue_name,
    const OCI_Char    *queue_table,
    OCI_QueueType   queue_type,
    OCI_UInt32      max_retries,
    OCI_UInt32      retry_delay,
    OCI_UInt32      retention_time,
    OCI_Boolean     dependency_tracking,
    const OCI_Char    *comment
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    OCI_Statement *st = NULL;

    CHECK_PTR(OCI_IPC_CONNECTION, con);
    CHECK_PTR(OCI_IPC_STRING,     queue_name);
    CHECK_PTR(OCI_IPC_STRING,     queue_table);
    CHECK_ENUM_VALUE(queue_type, QueueTypeValues, OCI_TEXT("Queue type"));

    st = OcilibStatementCreate(con);
    CHECK_NULL(st);

    CHECK
    (
        OcilibStatementPrepare
        (
            st,
            OCI_TEXT("DECLARE ")
            OCI_TEXT("    v_dependency_tracking BOOLEAN  := FALSE; ")
            OCI_TEXT("BEGIN ")
            OCI_TEXT("    IF (:dependency_tracking = 1) then ")
            OCI_TEXT("        v_dependency_tracking := TRUE; ")
            OCI_TEXT("    END IF; ")
            OCI_TEXT("    DBMS_AQADM.CREATE_QUEUE ")
            OCI_TEXT("    (")
            OCI_TEXT("        queue_name           => :queue_name, ")
            OCI_TEXT("        queue_table          => :queue_table, ")
            OCI_TEXT("        queue_type           => :queue_type, ")
            OCI_TEXT("        max_retries          => :max_retries, ")
            OCI_TEXT("        retry_delay          => :retry_delay, ")
            OCI_TEXT("        retention_time       => :retention_time, ")
            OCI_TEXT("        dependency_tracking  => v_dependency_tracking, ")
            OCI_TEXT("        comment              => :comment ")
            OCI_TEXT("    ); ")
            OCI_TEXT("END; ")
        )
    );

    CHECK_NULL(OcilibStatementBindString(st, OCI_TEXT(":queue_name"), (OCI_Char *) queue_name, 0, OCI_BDM_IN));
    CHECK_NULL(OcilibStatementBindString(st, OCI_TEXT(":queue_table"), (OCI_Char *)  queue_table, 0, OCI_BDM_IN));
    CHECK_NULL(OcilibStatementBindUInt32(st, OCI_TEXT(":queue_type"),  &queue_type, OCI_BDM_IN));
    CHECK_NULL(OcilibStatementBindUInt32(st, OCI_TEXT(":max_retries"),  &max_retries, OCI_BDM_IN));
    CHECK_NULL(OcilibStatementBindUInt32(st, OCI_TEXT(":retry_delay"),  &retry_delay, OCI_BDM_IN));
    CHECK_NULL(OcilibStatementBindUInt32(st, OCI_TEXT(":retention_time"),  &retention_time, OCI_BDM_IN));
    CHECK_NULL(OcilibStatementBindInt32(st, OCI_TEXT(":dependency_tracking"),  &dependency_tracking, OCI_BDM_IN));
    CHECK_NULL(OcilibStatementBindString(st, OCI_TEXT(":comment"), (OCI_Char *) (comment ? comment : OCI_STRING_EMPTY), 0, OCI_BDM_IN));

    CHECK(OcilibStatementExecutePrepared(st));

    SET_SUCCESS();

    CLEANUP_AND_EXIT_FUNC
    (
        if (NULL != st)
        {
            OcilibStatementFree(st);
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibQueueAlter
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibQueueAlter
(
    OCI_Connection *con,
    const OCI_Char    *queue_name,
    OCI_UInt32      max_retries,
    OCI_UInt32      retry_delay,
    OCI_UInt32      retention_time,
    const OCI_Char    *comment
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    OCI_Statement *st = NULL;

    CHECK_PTR(OCI_IPC_CONNECTION, con);
    CHECK_PTR(OCI_IPC_STRING,     queue_name);

    st = OcilibStatementCreate(con);
    CHECK_NULL(st);

    CHECK
    (
        OcilibStatementPrepare
        (
            st,
            OCI_TEXT("BEGIN ")
            OCI_TEXT("    DBMS_AQADM.ALTER_QUEUE ")
            OCI_TEXT("    (")
            OCI_TEXT("        queue_name           => :queue_name, ")
            OCI_TEXT("        max_retries          => :max_retries, ")
            OCI_TEXT("        retry_delay          => :retry_delay, ")
            OCI_TEXT("        retention_time       => :retention_time, ")
            OCI_TEXT("        comment              => :comment ")
            OCI_TEXT("    ); ")
            OCI_TEXT("END; ")
        )
    );

    CHECK_NULL(OcilibStatementBindString(st, OCI_TEXT(":queue_name"),  (OCI_Char *) queue_name, 0, OCI_BDM_IN));
    CHECK_NULL(OcilibStatementBindUInt32(st, OCI_TEXT(":max_retries"),  &max_retries, OCI_BDM_IN));
    CHECK_NULL(OcilibStatementBindUInt32(st, OCI_TEXT(":retry_delay"),  &retry_delay, OCI_BDM_IN));
    CHECK_NULL(OcilibStatementBindUInt32(st, OCI_TEXT(":retention_time"),  &retention_time, OCI_BDM_IN));
    CHECK_NULL(OcilibStatementBindString(st, OCI_TEXT(":comment"), (OCI_Char *) (comment ? comment : OCI_STRING_EMPTY), 0, OCI_BDM_IN));

    CHECK(OcilibStatementExecutePrepared(st));

    SET_SUCCESS();

    CLEANUP_AND_EXIT_FUNC
    (
        if (NULL != st)
        {
            OcilibStatementFree(st);
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibQueueDrop
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibQueueDrop
(
    OCI_Connection *con,
    const OCI_Char    *queue_name
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    OCI_Statement *st = NULL;

    CHECK_PTR(OCI_IPC_CONNECTION, con);
    CHECK_PTR(OCI_IPC_STRING,     queue_name);

    st = OcilibStatementCreate(con);
    CHECK_NULL(st);

    CHECK
    (
        OcilibStatementPrepare
        (
            st,
            OCI_TEXT("BEGIN ")
            OCI_TEXT("    DBMS_AQADM.DROP_QUEUE ")
            OCI_TEXT("    (")
            OCI_TEXT("        queue_name  => :queue_name ")
            OCI_TEXT("    ); ")
            OCI_TEXT("END; ")
        )
    );

    CHECK_NULL(OcilibStatementBindString(st, OCI_TEXT(":queue_name"),  (OCI_Char *) queue_name, 0, OCI_BDM_IN));

    CHECK(OcilibStatementExecutePrepared(st));

    SET_SUCCESS();

    CLEANUP_AND_EXIT_FUNC
    (
        if (NULL != st)
        {
            OcilibStatementFree(st);
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibQueueStart
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibQueueStart
(
    OCI_Connection *con,
    const OCI_Char    *queue_name,
    OCI_Boolean     enqueue,
    OCI_Boolean     dequeue
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    OCI_Statement *st = NULL;

    CHECK_PTR(OCI_IPC_CONNECTION, con);
    CHECK_PTR(OCI_IPC_STRING,     queue_name);

    st = OcilibStatementCreate(con);
    CHECK_NULL(st);

    CHECK
    (
        OcilibStatementPrepare
        (
            st,
            OCI_TEXT("DECLARE ")
            OCI_TEXT("    v_enqueue BOOLEAN  := FALSE; ")
            OCI_TEXT("    v_dequeue BOOLEAN  := FALSE; ")
            OCI_TEXT("BEGIN ")
            OCI_TEXT("    IF (:enqueue = 1) then ")
            OCI_TEXT("        v_enqueue := TRUE; ")
            OCI_TEXT("    END IF; ")
            OCI_TEXT("    IF (:dequeue = 1) then ")
            OCI_TEXT("        v_dequeue := TRUE; ")
            OCI_TEXT("    END IF; ")
            OCI_TEXT("    DBMS_AQADM.START_QUEUE ")
            OCI_TEXT("   (")
            OCI_TEXT("       queue_name => :queue_name, ")
            OCI_TEXT("       enqueue    => v_enqueue, ")
            OCI_TEXT("       dequeue    => v_dequeue ")
            OCI_TEXT("   ); ")
            OCI_TEXT("END; ")
        )
    );

    CHECK_NULL(OcilibStatementBindString(st, OCI_TEXT(":queue_name"),  (OCI_Char *) queue_name, 0, OCI_BDM_IN));
    CHECK_NULL(OcilibStatementBindInt32(st, OCI_TEXT(":enqueue"),  &enqueue, OCI_BDM_IN));
    CHECK_NULL(OcilibStatementBindInt32(st, OCI_TEXT(":dequeue"),  &dequeue, OCI_BDM_IN));

    CHECK(OcilibStatementExecutePrepared(st));

    SET_SUCCESS();

    CLEANUP_AND_EXIT_FUNC
    (
        if (NULL != st)
        {
            OcilibStatementFree(st);
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibQueueStop
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibQueueStop
(
    OCI_Connection *con,
    const OCI_Char    *queue_name,
    OCI_Boolean     enqueue,
    OCI_Boolean     dequeue,
    OCI_Boolean     wait
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    OCI_Statement *st = NULL;

    CHECK_PTR(OCI_IPC_CONNECTION, con);
    CHECK_PTR(OCI_IPC_STRING,     queue_name);

    st = OcilibStatementCreate(con);
    CHECK_NULL(st);

    CHECK
    (
        OcilibStatementPrepare
        (
            st,
            OCI_TEXT("DECLARE ")
            OCI_TEXT("    v_enqueue BOOLEAN  := FALSE; ")
            OCI_TEXT("    v_dequeue BOOLEAN  := FALSE; ")
            OCI_TEXT("    v_wait    BOOLEAN  := FALSE; ")
            OCI_TEXT("BEGIN ")
            OCI_TEXT("    IF (:enqueue = 1) then ")
            OCI_TEXT("        v_enqueue := TRUE; ")
            OCI_TEXT("    END IF; ")
            OCI_TEXT("    IF (:dequeue = 1) then ")
            OCI_TEXT("        v_dequeue := TRUE; ")
            OCI_TEXT("    END IF; ")
            OCI_TEXT("    IF (:wait = 1) then ")
            OCI_TEXT("        v_wait := TRUE; ")
            OCI_TEXT("    END IF; ")
            OCI_TEXT("    DBMS_AQADM.STOP_QUEUE ")
            OCI_TEXT("   (")
            OCI_TEXT("       queue_name => :queue_name, ")
            OCI_TEXT("       enqueue    => v_enqueue, ")
            OCI_TEXT("       dequeue    => v_dequeue, ")
            OCI_TEXT("       wait       => v_wait ")
            OCI_TEXT("   ); ")
            OCI_TEXT("END; ")
        )
    );

    CHECK_NULL(OcilibStatementBindString(st, OCI_TEXT(":queue_name"),  (OCI_Char *) queue_name, 0, OCI_BDM_IN));
    CHECK_NULL(OcilibStatementBindInt32(st, OCI_TEXT(":enqueue"),  &enqueue, OCI_BDM_IN));
    CHECK_NULL(OcilibStatementBindInt32(st, OCI_TEXT(":dequeue"),  &dequeue, OCI_BDM_IN));
    CHECK_NULL(OcilibStatementBindInt32(st, OCI_TEXT(":wait"),  &wait, OCI_BDM_IN));

    CHECK(OcilibStatementExecutePrepared(st));

    SET_SUCCESS();

    CLEANUP_AND_EXIT_FUNC
    (
        if (NULL != st)
        {
            OcilibStatementFree(st);
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibQueueTableCreate
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibQueueTableCreate
(
    OCI_Connection   *con,
    const OCI_Char      *queue_table,
    const OCI_Char      *queue_payload_type,
    const OCI_Char      *storage_clause,
    const OCI_Char      *sort_list,
    OCI_Boolean       multiple_consumers,
    OCI_QueueGrouping message_grouping,
    const OCI_Char      *comment,
    OCI_UInt32        primary_instance,
    OCI_UInt32        secondary_instance,
    const OCI_Char      *compatible
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    OCI_Statement *st = NULL;

    CHECK_PTR(OCI_IPC_CONNECTION, con);
    CHECK_PTR(OCI_IPC_STRING,     queue_table);
    CHECK_PTR(OCI_IPC_STRING,     queue_payload_type);
    CHECK_ENUM_VALUE(message_grouping, GroupingModeValues, OCI_TEXT("Grouping mode"));

    st = OcilibStatementCreate(con);
    CHECK_NULL(st);

    CHECK
    (
        OcilibStatementPrepare
        (
            st,
            OCI_TEXT("DECLARE ")
            OCI_TEXT("    v_multiple_consumers BOOLEAN  := FALSE; ")
            OCI_TEXT("BEGIN ")
            OCI_TEXT("    IF (:multiple_consumers = 1) then ")
            OCI_TEXT("        v_multiple_consumers := TRUE; ")
            OCI_TEXT("    END IF; ")
            OCI_TEXT("    DBMS_AQADM.CREATE_QUEUE_TABLE ")
            OCI_TEXT("   (")
            OCI_TEXT("       queue_table        => :queue_table, ")
            OCI_TEXT("       queue_payload_type => :queue_payload_type, ")
            OCI_TEXT("       storage_clause     => :storage_clause, ")
            OCI_TEXT("       sort_list          => :sort_list, ")
            OCI_TEXT("       multiple_consumers => v_multiple_consumers, ")
            OCI_TEXT("       message_grouping   => :message_grouping, ")
            OCI_TEXT("       comment            => :comment, ")
            OCI_TEXT("       primary_instance   => :primary_instance, ")
            OCI_TEXT("       secondary_instance => :secondary_instance, ")
            OCI_TEXT("       compatible         => :compatible")
            OCI_TEXT("   ); ")
            OCI_TEXT("END; ")
        )
    );

    CHECK_NULL(OcilibStatementBindString(st, OCI_TEXT(":queue_table"), (OCI_Char *) queue_table, 0, OCI_BDM_IN));
    CHECK_NULL(OcilibStatementBindString(st, OCI_TEXT(":queue_payload_type"), (OCI_Char *) queue_payload_type, 0, OCI_BDM_IN));
    CHECK_NULL(OcilibStatementBindString(st, OCI_TEXT(":storage_clause"), (OCI_Char *) (storage_clause ? storage_clause : OCI_STRING_EMPTY), 0, OCI_BDM_IN));
    CHECK_NULL(OcilibStatementBindString(st, OCI_TEXT(":sort_list"), (OCI_Char *) (sort_list ? sort_list : OCI_STRING_EMPTY), 0, OCI_BDM_IN));
    CHECK_NULL(OcilibStatementBindInt32(st, OCI_TEXT(":multiple_consumers"),  &multiple_consumers, OCI_BDM_IN));
    CHECK_NULL(OcilibStatementBindUInt32(st, OCI_TEXT(":message_grouping"),  &message_grouping, OCI_BDM_IN));
    CHECK_NULL(OcilibStatementBindString(st, OCI_TEXT(":comment"), (OCI_Char *)( comment ? comment : OCI_STRING_EMPTY), 0, OCI_BDM_IN));
    CHECK_NULL(OcilibStatementBindUInt32(st, OCI_TEXT(":primary_instance"),  &primary_instance, OCI_BDM_IN));
    CHECK_NULL(OcilibStatementBindUInt32(st, OCI_TEXT(":secondary_instance"),  &secondary_instance, OCI_BDM_IN));
    CHECK_NULL(OcilibStatementBindString(st, OCI_TEXT(":compatible"), (OCI_Char *) (compatible ? compatible : OCI_STRING_EMPTY), 0, OCI_BDM_IN));

    CHECK(OcilibStatementExecutePrepared(st));

    SET_SUCCESS();

    CLEANUP_AND_EXIT_FUNC
    (
        if (NULL != st)
        {
            OcilibStatementFree(st);
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibQueueTableAlter
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibQueueTableAlter
(
    OCI_Connection *con,
    const OCI_Char    *queue_table,
    const OCI_Char    *comment,
    OCI_UInt32      primary_instance,
    OCI_UInt32      secondary_instance
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    OCI_Statement *st = NULL;

    CHECK_PTR(OCI_IPC_CONNECTION, con);
    CHECK_PTR(OCI_IPC_STRING,     queue_table);

    st = OcilibStatementCreate(con);
    CHECK_NULL(st);

    CHECK
    (
        OcilibStatementPrepare
        (
            st,
            OCI_TEXT("BEGIN ")
            OCI_TEXT("    DBMS_AQADM.ALTER_QUEUE_TABLE ")
            OCI_TEXT("   (")
            OCI_TEXT("       queue_table        => :queue_table, ")
            OCI_TEXT("       comment            => :comment, ")
            OCI_TEXT("       primary_instance   => :primary_instance, ")
            OCI_TEXT("       secondary_instance => :secondary_instance ")
            OCI_TEXT("   ); ")
            OCI_TEXT("END; ")
        )
    );

    CHECK_NULL(OcilibStatementBindString(st, OCI_TEXT(":queue_table"), (OCI_Char *)  queue_table, 0, OCI_BDM_IN));
    CHECK_NULL(OcilibStatementBindString(st, OCI_TEXT(":comment"),  (OCI_Char *) (comment ?  comment : OCI_STRING_EMPTY), 0, OCI_BDM_IN));
    CHECK_NULL(OcilibStatementBindUInt32(st, OCI_TEXT(":primary_instance"),  &primary_instance, OCI_BDM_IN));
    CHECK_NULL(OcilibStatementBindUInt32(st, OCI_TEXT(":secondary_instance"),  &secondary_instance, OCI_BDM_IN));

    CHECK(OcilibStatementExecutePrepared(st));

    SET_SUCCESS();

    CLEANUP_AND_EXIT_FUNC
    (
        if (NULL != st)
        {
            OcilibStatementFree(st);
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibQueueTableDrop
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibQueueTableDrop
(
    OCI_Connection *con,
    const OCI_Char    *queue_table,
    OCI_Boolean     force
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    OCI_Statement *st = NULL;

    CHECK_PTR(OCI_IPC_CONNECTION, con);
    CHECK_PTR(OCI_IPC_STRING,     queue_table);

    st = OcilibStatementCreate(con);
    CHECK_NULL(st);

    CHECK
    (
        OcilibStatementPrepare
        (
            st,
            OCI_TEXT("DECLARE ")
            OCI_TEXT("    v_force       BOOLEAN  := FALSE; ")
            OCI_TEXT("BEGIN ")
            OCI_TEXT("    IF (:force = 1) then ")
            OCI_TEXT("        v_force := TRUE; ")
            OCI_TEXT("    END IF; ")
            OCI_TEXT("    DBMS_AQADM.DROP_QUEUE_TABLE ")
            OCI_TEXT("   (")
            OCI_TEXT("       queue_table  => :queue_table, ")
            OCI_TEXT("       force        => v_force ")
            OCI_TEXT("   ); ")
            OCI_TEXT("END; ")
        )
    );

    CHECK_NULL(OcilibStatementBindString(st, OCI_TEXT(":queue_table"), (OCI_Char *)queue_table, 0, OCI_BDM_IN));
    CHECK_NULL(OcilibStatementBindInt32(st, OCI_TEXT(":force"), &force, OCI_BDM_IN));

    CHECK(OcilibStatementExecutePrepared(st));

    SET_SUCCESS();

    CLEANUP_AND_EXIT_FUNC
    (
        if (NULL != st)
        {
            OcilibStatementFree(st);
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibQueueTablePurge
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibQueueTablePurge
(
    OCI_Connection    *con,
    const OCI_Char       *queue_table,
    const OCI_Char       *purge_condition,
    OCI_Boolean        block,
    OCI_QueuePurgeMode delivery_mode
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    OCI_Statement *st = NULL;

    CHECK_PTR(OCI_IPC_CONNECTION, con);
    CHECK_PTR(OCI_IPC_STRING,     queue_table);
    CHECK_ENUM_VALUE(delivery_mode, DeliveryModeValues, OCI_TEXT("Delivery mode"));
    CHECK(con->ver_num >= OCI_10_1);

    st = OcilibStatementCreate(con);
    CHECK_NULL(st);

    CHECK
    (
        OcilibStatementPrepare
        (
            st,
            OCI_TEXT("DECLARE ")
            OCI_TEXT("    v_purge_options DBMS_AQADM.AQ$_PURGE_OPTIONS_T; ")
            OCI_TEXT("    v_block         BOOLEAN := FALSE; ")
            OCI_TEXT("BEGIN ")
            OCI_TEXT("    v_purge_options.block         := FALSE; ")
            OCI_TEXT("    v_purge_options.delivery_mode := :delivery_mode; ")
            OCI_TEXT("    IF (:block = 1) then ")
            OCI_TEXT("        v_purge_options.block := TRUE; ")
            OCI_TEXT("    END IF; ")
            OCI_TEXT("    DBMS_AQADM.PURGE_QUEUE_TABLE ")
            OCI_TEXT("    (")
            OCI_TEXT("        queue_table      => :queue_table, ")
            OCI_TEXT("        purge_condition  => :purge_condition, ")
            OCI_TEXT("        purge_options    => v_purge_options ")
            OCI_TEXT("   ); ")
            OCI_TEXT("END; ")
        )
    );

    CHECK_NULL(OcilibStatementBindString(st, OCI_TEXT(":queue_table"), (OCI_Char *)queue_table, 0, OCI_BDM_IN));
    CHECK_NULL(OcilibStatementBindString(st, OCI_TEXT(":purge_condition"), (OCI_Char *) (purge_condition ? purge_condition : OCI_STRING_EMPTY),
                                         0, OCI_BDM_IN));
    CHECK_NULL(OcilibStatementBindInt32(st, OCI_TEXT(":block"), &block, OCI_BDM_IN));
    CHECK_NULL(OcilibStatementBindUInt32(st, OCI_TEXT(":delivery_mode"), &delivery_mode, OCI_BDM_IN));

    CHECK(OcilibStatementExecutePrepared(st));

    SET_SUCCESS();

    CLEANUP_AND_EXIT_FUNC
    (
        if (NULL != st)
        {
            OcilibStatementFree(st);
        }
    );
}

/* --------------------------------------------------------------------------------------------- *
 * OcilibQueueTableMigrate
 * --------------------------------------------------------------------------------------------- */

OCI_Boolean OcilibQueueTableMigrate
(
    OCI_Connection *con,
    const OCI_Char    *queue_table,
    const OCI_Char    *compatible
)
{
    ENTER_FUNC
    (
        /* returns */ OCI_Boolean, FALSE,
        /* context */ OCI_IPC_CONNECTION, con
    );

    OCI_Statement *st = NULL;

    CHECK_PTR(OCI_IPC_CONNECTION, con);
    CHECK_PTR(OCI_IPC_STRING,     queue_table);
    CHECK_PTR(OCI_IPC_STRING,     compatible);

    st = OcilibStatementCreate(con);
    CHECK_NULL(st);

    CHECK
    (
        OcilibStatementPrepare
        (
            st,
            OCI_TEXT("BEGIN ")
            OCI_TEXT("   DBMS_AQADM.MIGRATE_QUEUE_TABLE")
            OCI_TEXT("   (")
            OCI_TEXT("       queue_table => :queue_table, ")
            OCI_TEXT("       compatible  => :compatible ")
            OCI_TEXT("   );")
            OCI_TEXT("END;")
        )
    );

    CHECK_NULL(OcilibStatementBindString(st, OCI_TEXT(":queue_table"), (OCI_Char *)queue_table, 0, OCI_BDM_IN));
    CHECK_NULL(OcilibStatementBindString(st, OCI_TEXT(":compatible"), (OCI_Char *)compatible, 0, OCI_BDM_IN));

    CHECK(OcilibStatementExecutePrepared(st));

    SET_SUCCESS();

    CLEANUP_AND_EXIT_FUNC
    (
        if (NULL != st)
        {
            OcilibStatementFree(st);
        }
    );
}
