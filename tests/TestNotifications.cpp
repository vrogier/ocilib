#include "ocilib_tests.h"

namespace TestCApi
{
    constexpr OCI_Size SingleDDL1ExpectedEventsCount{ 1 };
    constexpr OCI_Size SingleDDL2ExpectedEventsCount{ 2 };
    constexpr OCI_Size MultipleDDLExpectedEventsCount{ 2 };
    constexpr OCI_Size MultipleDMLExpectedEventsCount{ 5 };

    static std::atomic<OCI_Size> SingleDDL1EventCount{ 0 };
    static std::atomic<OCI_Size> SingleDDL2EventCount{ 0 };
    static std::atomic<OCI_Size> MultipleDDLEventCount{ 0 };
    static std::atomic<OCI_Size> MultipleDMLEventCount{ 0 };

    struct Event
    {
        String SubName;
        String ObjectName;
        OCI_UInt32 Type;
        OCI_UInt32 Operation;
    };

    /* deferred to first use: USR is populated by LoadTestConfig() in main(),
       after dynamic initializers have run */
    static const std::array< Event, SingleDDL1ExpectedEventsCount>& SingleDDL1ExpectedEvents()
    {
        static const std::array< Event, SingleDDL1ExpectedEventsCount> events
        {
            Event
            {
                OCI_TEXT("sub-1"),
                String(USR) + OCI_TEXT(".TestTableSingleDDL1"),
                OCI_ENT_OBJECT_CHANGED,
                OCI_ONT_ALTER
            }
        };
        return events;
    }

    static const std::array< Event, SingleDDL2ExpectedEventsCount>& SingleDDL2ExpectedEvents()
    {
        static const std::array< Event, SingleDDL2ExpectedEventsCount> events
        {
            Event
            {
                OCI_TEXT("sub-2"),
                String(USR) + OCI_TEXT(".TestTableSingleDDL2"),
                OCI_ENT_OBJECT_CHANGED,
                OCI_ONT_ALTER
            },
            Event
            {
                OCI_TEXT("sub-2"),
                String(USR) + OCI_TEXT(".TestTableSingleDDL2"),
                OCI_ENT_OBJECT_CHANGED,
                OCI_ONT_ALTER
            }
        };
        return events;
    }

    static const std::array< Event, MultipleDDLExpectedEventsCount>& MultipleDDLExpectedEvents()
    {
        static const std::array< Event, MultipleDDLExpectedEventsCount> events
        {
            Event
            {
                OCI_TEXT("sub-3"),
                String(USR) + OCI_TEXT(".TestTableMultipleDDLTable1"),
                OCI_ENT_OBJECT_CHANGED,
                OCI_ONT_ALTER
            },
            Event
            {
                OCI_TEXT("sub-3"),
                String(USR) + OCI_TEXT(".TestTableMultipleDDLTable2"),
                OCI_ENT_OBJECT_CHANGED,
                OCI_ONT_ALTER
            }
        };
        return events;
    }

    static const std::array< Event, MultipleDMLExpectedEventsCount>& MultipleDMLExpectedEvents()
    {
        static const std::array< Event, MultipleDMLExpectedEventsCount> events
        {
            Event
            {
                OCI_TEXT("sub-4"),
                String(USR) + OCI_TEXT(".TestTableMultipleDML"),
                OCI_ENT_OBJECT_CHANGED,
                OCI_ONT_INSERT
            },
            Event
            {
                OCI_TEXT("sub-4"),
                String(USR) + OCI_TEXT(".TestTableMultipleDML"),
                OCI_ENT_OBJECT_CHANGED,
                OCI_ONT_INSERT
            },
            Event
            {
                OCI_TEXT("sub-4"),
                String(USR) + OCI_TEXT(".TestTableMultipleDML"),
                OCI_ENT_OBJECT_CHANGED,
                OCI_ONT_UPDATE
            },
            Event
            {
                OCI_TEXT("sub-4"),
                String(USR) + OCI_TEXT(".TestTableMultipleDML"),
                OCI_ENT_OBJECT_CHANGED,
                OCI_ONT_DELETE
            },
            Event
            {
                OCI_TEXT("sub-4"),
                String(USR) + OCI_TEXT(".TestTableMultipleDML"),
                OCI_ENT_OBJECT_CHANGED,
                OCI_ONT_DELETE
            }
        };
        return events;
    }

    static void CheckEvent(const Event& evt, OCI_Event* event)
    {
        const auto sub = OCI_EventGetSubscription(event);
        ASSERT_NE(nullptr, sub);

        EXPECT_EQ(ToUpper(evt.SubName), ToUpper(OCI_SubscriptionGetName(sub)));
        EXPECT_NE(nullptr, OCI_EventGetDatabase(event));
        EXPECT_EQ(evt.Type, OCI_EventGetType(event));
        EXPECT_EQ(evt.Operation, OCI_EventGetOperation(event));
        EXPECT_EQ(ToUpper(evt.ObjectName), ToUpper(OCI_EventGetObject(event)));
    }

    static void SingleDDL1EventEventHandler(OCI_Event* event)
    {
        EXPECT_TRUE(SingleDDL1EventCount < SingleDDL1ExpectedEvents().size());

        CheckEvent(SingleDDL1ExpectedEvents()[SingleDDL1EventCount], event);

        SingleDDL1EventCount++;
    }

    static void SingleDDL2EventEventHandler(OCI_Event* event)
    {
        EXPECT_TRUE(SingleDDL2EventCount < SingleDDL2ExpectedEvents().size());

        CheckEvent(SingleDDL2ExpectedEvents()[SingleDDL2EventCount], event);

        SingleDDL2EventCount++;
    }


    static void MultipleDDLEventEventHandler(OCI_Event* event)
    {
        EXPECT_TRUE(MultipleDDLEventCount < MultipleDDLExpectedEvents().size());

        CheckEvent(MultipleDDLExpectedEvents()[MultipleDDLEventCount], event);

        MultipleDDLEventCount++;
    }

    static void MultipleDMLEventEventHandler(OCI_Event* event)
    {
        EXPECT_TRUE(MultipleDMLEventCount < MultipleDMLExpectedEvents().size());

        CheckEvent(MultipleDMLExpectedEvents()[MultipleDMLEventCount], event);

        MultipleDMLEventCount++;
    }

    TEST(TestNotifications, AlterWatchedTableOnce_RaisesOneNotification)
    {
        ExecDML(OCI_TEXT("drop table TestTableSingleDDL1"));
        ExecDML(OCI_TEXT("create table TestTableSingleDDL1(code number)"));

        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto sub = OCI_SubscriptionCreate(conn, OCI_TEXT("sub-1"), OCI_CNT_ALL, SingleDDL1EventEventHandler, OCI_SRM_DEFAULT, 0);
        ASSERT_NE(nullptr, sub);

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementPrepare(stmt, OCI_TEXT("select * from TestTableSingleDDL1")));
        ASSERT_TRUE(OCI_SubscriptionAddStatement(sub, stmt));

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("alter table TestTableSingleDDL1 add price number")));

        Sleep(1000);

        ASSERT_EQ(SingleDDL1ExpectedEvents().size(), SingleDDL1EventCount);

        ASSERT_TRUE(OCI_SubscriptionUnregister(sub));
        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("drop table TestTableSingleDDL1"));
    }

    TEST(TestNotifications, AlterWatchedTableTwice_RaisesTwoNotifications)
    {
        ExecDML(OCI_TEXT("drop table TestTableSingleDDL2"));
        ExecDML(OCI_TEXT("create table TestTableSingleDDL2(code number)"));

        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto sub = OCI_SubscriptionCreate(conn, OCI_TEXT("sub-2"), OCI_CNT_ALL, SingleDDL2EventEventHandler, OCI_SRM_DEFAULT, 0);
        ASSERT_NE(nullptr, sub);

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementPrepare(stmt, OCI_TEXT("select * from TestTableSingleDDL2")));
        ASSERT_TRUE(OCI_SubscriptionAddStatement(sub, stmt));

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("alter table TestTableSingleDDL2 add price1 number")));
        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("alter table TestTableSingleDDL2 add price2 number")));

        Sleep(1000);

        ASSERT_EQ(SingleDDL2ExpectedEvents().size(), SingleDDL2EventCount);

        ASSERT_TRUE(OCI_SubscriptionUnregister(sub));
        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("drop table TestTableSingleDDL2"));
    }

    TEST(TestNotifications, AlterTwoWatchedTables_RaisesNotificationForEach)
    {
        ExecDML(OCI_TEXT("drop table TestTableMultipleDDLTable1"));
        ExecDML(OCI_TEXT("drop table TestTableMultipleDDLTable2"));
        ExecDML(OCI_TEXT("create table TestTableMultipleDDLTable1(code number)"));
        ExecDML(OCI_TEXT("create table TestTableMultipleDDLTable2(code number)"));

        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto sub = OCI_SubscriptionCreate(conn, OCI_TEXT("sub-3"), OCI_CNT_ALL, MultipleDDLEventEventHandler, OCI_SRM_DEFAULT, 0);
        ASSERT_NE(nullptr, sub);

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);


        ASSERT_TRUE(OCI_StatementPrepare(stmt, OCI_TEXT("select * from TestTableMultipleDDLTable1")));
        ASSERT_TRUE(OCI_SubscriptionAddStatement(sub, stmt));

        ASSERT_TRUE(OCI_StatementPrepare(stmt, OCI_TEXT("select * from TestTableMultipleDDLTable2")));
        ASSERT_TRUE(OCI_SubscriptionAddStatement(sub, stmt));

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("alter table TestTableMultipleDDLTable1 add price number")));
        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("alter table TestTableMultipleDDLTable2 add price number")));

        Sleep(1000);

        ASSERT_EQ(MultipleDDLExpectedEvents().size(), MultipleDDLEventCount);

        ASSERT_TRUE(OCI_SubscriptionUnregister(sub));
        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("drop table TestTableMultipleDDLTable1"));
        ExecDML(OCI_TEXT("drop table TestTableMultipleDDLTable2"));
    }

    TEST(TestNotifications, InsertUpdateDeleteOnWatchedTable_RaisesRowNotifications)
    {
        ExecDML(OCI_TEXT("drop table TestTableMultipleDML"));
        ExecDML(OCI_TEXT("create table TestTableMultipleDML(code number)"));

        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto sub = OCI_SubscriptionCreate(conn, OCI_TEXT("sub-4"), OCI_CNT_ALL, MultipleDMLEventEventHandler, OCI_SRM_DEFAULT, 0);
        ASSERT_NE(nullptr, sub);

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementPrepare(stmt, OCI_TEXT("select * from TestTableMultipleDML")));
        ASSERT_TRUE(OCI_SubscriptionAddStatement(sub, stmt));

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("insert into TestTableMultipleDML(code) values (1)")));
        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("insert into TestTableMultipleDML(code) values (2)")));
        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("update TestTableMultipleDML set code = 3 where code = 2")));
        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("update TestTableMultipleDML set code = 4 where code = 999999"))); // shall not trigger event
        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("delete from TestTableMultipleDML where code = 1")));
        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("delete from TestTableMultipleDML where code = 3")));
        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("delete from TestTableMultipleDML where code = 77777"))); // shall not trigger event

        ASSERT_TRUE(OCI_ConnectionCommit(conn));

        Sleep(2000);

        ASSERT_EQ(MultipleDMLExpectedEvents().size(), MultipleDMLEventCount);

        ASSERT_TRUE(OCI_SubscriptionUnregister(sub));
        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("drop table TestTableMultipleDML"));
    }
}