#include <memory>
#include <thread>

    #include "ocilib_tests.h"

namespace TestCppApi
{
    using namespace ocilib;

    TEST(TestHandle, EnvironmentDestroyed_FreesConnection)
    {
        Connection con;

        {
            auto env = Environment(Environment::Default | Environment::Threaded);
            con = Connection(AuthInfo(env, USR, PWD), DBS);
            ASSERT_FALSE(con.IsNull());
        }

        ASSERT_TRUE(con.IsNull());
    }

    /* helper exposing the core-level unparented transient acquisition path:
       the only way a control can be registered in the store without being
       reachable through the ownership tree (the raw-pointer wrapper constructors
       are private to the public API) */
    class UnparentedDateHolder : public core::HandleHolder<OCI_Date*>
    {
    public:
        void AcquireUnparented(OCI_Date* handle)
        {
            AcquireTransient(handle, nullptr);
        }
    };

    TEST(TestHandle, EnvironmentDestroyed_UnparentedTransientOutlives_BecomesInertShell)
    {
        /* the store drain exists for exactly this case: a transient control
           registered without a parent is not reachable through the ownership
           tree, so the environment cascade cannot find it. The drain must still
           invalidate it, and destroying the shell after the environment is gone
           must be safe. */
        std::unique_ptr<UnparentedDateHolder> shell;
        OCI_Date* raw = nullptr;

        {
            auto env = Environment(Environment::Default | Environment::Threaded);
            raw = OCI_DateCreate(env.GetHandle());
            ASSERT_NE(raw, nullptr);

            shell = std::make_unique<UnparentedDateHolder>();
            shell->AcquireUnparented(raw);
            ASSERT_FALSE(shell->IsNull());
        }

        ASSERT_TRUE(shell->IsNull());

        /* dropping the shell now must not touch the dead store or Oracle memory;
           the raw Oracle handle itself was invalidated with its environment */
        shell.reset();
    }

    TEST(TestHandle, EnvironmentDestroyed_UnparentedTransientDiesFirst_NoStoreHazard)
    {
        /* companion case: the unparented wrapper dies before the environment.
           Its removal path must not corrupt the store that the drain walks later */
        OCI_Date* raw = nullptr;

        {
            auto env = Environment(Environment::Default | Environment::Threaded);
            raw = OCI_DateCreate(env.GetHandle());
            ASSERT_NE(raw, nullptr);

            {
                UnparentedDateHolder shell;
                shell.AcquireUnparented(raw);
                ASSERT_FALSE(shell.IsNull());
            }
        }

        SUCCEED();
    }

    TEST(TestHandle, ConnectionDestroyed_FreesStatement)
    {
        Environment& env = GetEnvironmentCpp();
        Statement stmt;

        {
            auto con = Connection(AuthInfo(env, USR, PWD), DBS);
            stmt = Statement(con);
            ASSERT_FALSE(stmt.IsNull());
        }

        ASSERT_TRUE(stmt.IsNull());
    }

    TEST(TestHandle, StatementDestroyed_FreesResultset)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        Resultset rs;

        {
            auto stmt = Statement(con);
            stmt.Execute(OCI_TEXT("SELECT 1 FROM dual"));
            rs = stmt.GetResultset();
            ASSERT_FALSE(rs.IsNull());
        }

        ASSERT_TRUE(rs.IsNull());
    }

    TEST(TestHandle, ConnectionDestroyed_FreesResultset)
    {
        Environment& env = GetEnvironmentCpp();
        Statement stmt;
        Resultset rs;

        {
            auto con = Connection(AuthInfo(env, USR, PWD), DBS);
            stmt = Statement(con);
            stmt.Execute(OCI_TEXT("SELECT 1 FROM dual"));
            rs = stmt.GetResultset();
            ASSERT_FALSE(stmt.IsNull());
            ASSERT_FALSE(rs.IsNull());
        }

        ASSERT_TRUE(stmt.IsNull());
        ASSERT_TRUE(rs.IsNull());
    }

    TEST(TestHandle, EnvironmentDestroyed_FreesResultset)
    {
        Statement stmt;
        Resultset rs;
        Connection con;

        {
            auto env = Environment(Environment::Default | Environment::Threaded);
            con = Connection(AuthInfo(env, USR, PWD), DBS);
            stmt = Statement(con);
            stmt.Execute(OCI_TEXT("SELECT 1 FROM dual"));
            rs = stmt.GetResultset();
            ASSERT_FALSE(rs.IsNull());
        }

        ASSERT_TRUE(con.IsNull());
        ASSERT_TRUE(stmt.IsNull());
        ASSERT_TRUE(rs.IsNull());
    }

    TEST(TestHandle, EnvironmentDestroyed_FreesNumber)
    {
        Number n;

        {
            auto env = Environment(Environment::Default | Environment::Threaded);
            n = Number(env, 0);
            ASSERT_FALSE(n.IsNull());
        }

        ASSERT_TRUE(n.IsNull());
    }

    TEST(TestHandle, EnvironmentDestroyed_FreesDate)
    {
        Date d;

        {
            auto env = Environment(Environment::Default | Environment::Threaded);
            d = Date::SysDate(env);
            ASSERT_FALSE(d.IsNull());
        }

        ASSERT_TRUE(d.IsNull());
    }

    TEST(TestHandle, EnvironmentDestroyed_FreesInterval)
    {
        Interval i;

        {
            auto env = Environment(Environment::Default | Environment::Threaded);
            i = Interval(env, Interval::DaySecond);
            ASSERT_FALSE(i.IsNull());
        }

        ASSERT_TRUE(i.IsNull());
    }

    TEST(TestHandle, EnvironmentDestroyed_FreesTimestamp)
    {
        Timestamp t;

        {
            auto env = Environment(Environment::Default | Environment::Threaded);
            t = Timestamp::SysTimestamp(env);
            ASSERT_FALSE(t.IsNull());
        }

        ASSERT_TRUE(t.IsNull());
    }

    TEST(TestHandle, ConnectionDestroyed_FreesLob)
    {
        Environment& env = GetEnvironmentCpp();
        Clob lob;

        {
            auto con = Connection(AuthInfo(env, USR, PWD), DBS);
            lob = Clob(con);
            ASSERT_FALSE(lob.IsNull());
        }

        ASSERT_TRUE(lob.IsNull());
    }

    TEST(TestHandle, ConnectionDestroyed_FreesFile)
    {
        Environment& env = GetEnvironmentCpp();
        File file;

        {
            auto con = Connection(AuthInfo(env, USR, PWD), DBS);
            file = File(con);
            ASSERT_FALSE(file.IsNull());
        }

        ASSERT_TRUE(file.IsNull());
    }

    TEST(TestHandle, TypeInfoDestroyed_KeepsObject)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        Object obj;

        {
            ExecDML(OCI_TEXT("create or replace type TestHandleTypeCpp as object(code number, name varchar2(30))"));
            auto ti = TypeInfo(con, OCI_TEXT("TestHandleTypeCpp"), TypeInfo::Type);
            obj = Object(ti);
            ASSERT_FALSE(obj.IsNull());
        }

        /* objects are owned by the connection, not by the type info */
        ASSERT_FALSE(obj.IsNull());

        ExecDML(OCI_TEXT("drop type TestHandleTypeCpp force"));
    }

    TEST(TestHandle, ConnectionDestroyed_FreesObject)
    {
        Environment& env = GetEnvironmentCpp();
        Object obj;

        {
            auto con = Connection(AuthInfo(env, USR, PWD), DBS);
            ExecDML(OCI_TEXT("create or replace type TestHandleTypeCpp as object(code number, name varchar2(30))"));
            auto ti = TypeInfo(con, OCI_TEXT("TestHandleTypeCpp"), TypeInfo::Type);
            obj = Object(ti);
            ASSERT_FALSE(obj.IsNull());
        }

        ASSERT_TRUE(obj.IsNull());
        ExecDML(OCI_TEXT("drop type TestHandleTypeCpp force"));
    }

    TEST(TestHandle, ConnectionDestroyed_FreesCollection)
    {
        Environment& env = GetEnvironmentCpp();
        Collection<String> coll;

        {
            auto con = Connection(AuthInfo(env, USR, PWD), DBS);
            auto ti = TypeInfo(con, OCI_TEXT("SYS.ODCIVARCHAR2LIST"), TypeInfo::Type);
            coll = Collection<String>(ti);
            ASSERT_FALSE(coll.IsNull());
        }

        ASSERT_TRUE(coll.IsNull());
    }

    TEST(TestHandle, ConnectionDestroyed_FreesTypeInfoAndObject)
    {
        Environment& env = GetEnvironmentCpp();
        TypeInfo ti;
        Object obj;

        {
            auto con = Connection(AuthInfo(env, USR, PWD), DBS);
            ExecDML(OCI_TEXT("create or replace type TestHandleTypeCpp as object(code number, name varchar2(30))"));
            ti = TypeInfo(con, OCI_TEXT("TestHandleTypeCpp"), TypeInfo::Type);
            obj = Object(ti);
            ASSERT_FALSE(ti.IsNull());
            ASSERT_FALSE(obj.IsNull());
        }

        ASSERT_TRUE(ti.IsNull());
        ASSERT_TRUE(obj.IsNull());
        ExecDML(OCI_TEXT("drop type TestHandleTypeCpp force"));
    }

    /* C2/C3-class coverage: user-data round-trip on the C++ layer and
       ownership semantics on copy/assignment and null handles */

    TEST(TestHandleCpp, UserDataRoundTrip_OnConnection_PersistsAcrossCopies)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        int token = 42;

        con.SetUserData(&token);

        auto copy = con;
        ASSERT_EQ(&token, con.GetUserData());
        ASSERT_EQ(&token, copy.GetUserData());
    }

    TEST(TestHandleCpp, UserData_OnDefaultHandle_QuietlyIgnored)
    {
        /* OCI_HandleSetUserData on NULL is a silent safe-fail (no error raised)
           -> core::Check does not throw -> the call is a no-op */
        Connection con;
        ASSERT_TRUE(con.IsNull());

        ASSERT_NO_THROW(con.SetUserData(nullptr));
        ASSERT_EQ(nullptr, con.GetUserData());
    }

    TEST(TestHandleCpp, AssignedHandle_SharesLifetime_NotIndependent)
    {
        Environment& env = GetEnvironmentCpp();
        Statement stmt1;
        Statement stmt2;

        {
            auto con = Connection(AuthInfo(env, USR, PWD), DBS);
            stmt1 = Statement(con);
            stmt2 = stmt1;
        }

        /* both references to the same underlying statement die together */
        ASSERT_TRUE(stmt1.IsNull());
        ASSERT_TRUE(stmt2.IsNull());
    }
    /* resultset transient pinning: the C getters reuse the same raw object
       handle per column for the whole life of the resultset, so repeated
       access must share a single control block. These tests are also the
       tripwire for the C-layer object-reuse behavior the pinning relies on:
       if src/resultset.c GET_HANDLE ever stops reusing def->obj, the sharing
       assertions below start failing. */

    TEST(TestHandleCpp, ResultsetGetter_SameColumnRepeated_SharesControl)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        Statement stmt(con);

        stmt.Execute(OCI_TEXT("SELECT SYSDATE AS D FROM dual"));
        auto rs = stmt.GetResultset();
        ASSERT_TRUE(rs.Next());

        core::HandleControlBase* control = nullptr;

        {
            Date a = rs.Get<Date>(0);
            Date b = rs.Get<Date>(0);
            ASSERT_EQ(a.GetHandleControl(), b.GetHandleControl());
            control = a.GetHandleControl();
        }

        /* the pinned control survives the wrappers and is reused */
        Date c = rs.Get<Date>(0);
        ASSERT_EQ(control, c.GetHandleControl());
    }

    TEST(TestHandleCpp, ResultsetGetter_ByNameAndIndex_ShareControl)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        Statement stmt(con);

        stmt.Execute(OCI_TEXT("SELECT SYSDATE AS D FROM dual"));
        auto rs = stmt.GetResultset();
        ASSERT_TRUE(rs.Next());

        Date byIndex = rs.Get<Date>(0);
        Date byName  = rs.Get<Date>(OCI_TEXT("D"));
        ASSERT_EQ(byIndex.GetHandleControl(), byName.GetHandleControl());
    }

    TEST(TestHandleCpp, ResultsetGetter_ValueHeldAcrossNext_SharesHandleWithNewAccess)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        Statement stmt(con);

        stmt.Execute(OCI_TEXT("SELECT DATE '2020-01-01' + LEVEL AS D FROM dual CONNECT BY LEVEL <= 2"));
        auto rs = stmt.GetResultset();
        ASSERT_TRUE(rs.Next());

        Date d = rs.Get<Date>(0);
        auto* control = d.GetHandleControl();

        ASSERT_TRUE(rs.Next());

        Date e = rs.Get<Date>(0);
        /* same raw handle reused across rows -> same control; the held value
           follows the current row, which is the pre-existing behavior */
        ASSERT_EQ(control, e.GetHandleControl());
        ASSERT_TRUE(d == e);
    }

    TEST(TestHandleCpp, ResultsetGetter_StatementReexecuted_HeldValueBecomesNull)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        Statement stmt(con);

        stmt.Execute(OCI_TEXT("SELECT SYSDATE AS D FROM dual"));
        auto rs = stmt.GetResultset();
        ASSERT_TRUE(rs.Next());

        Date d = rs.Get<Date>(0);
        ASSERT_FALSE(d.IsNull());

        stmt.Execute(OCI_TEXT("SELECT SYSDATE AS D FROM dual"));

        ASSERT_TRUE(d.IsNull());
    }

    TEST(TestHandleCpp, ResultsetGetter_ResultsetReleased_HeldValueBecomesNull)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        Statement stmt(con);
        Date d;

        {
            stmt.Execute(OCI_TEXT("SELECT SYSDATE AS D FROM dual"));
            auto rs = stmt.GetResultset();
            ASSERT_TRUE(rs.Next());
            d = rs.Get<Date>(0);
            ASSERT_FALSE(d.IsNull());
        }

        ASSERT_TRUE(d.IsNull());
    }

    TEST(TestHandleCpp, ResultsetGetter_PinnableTypes_ShareControl)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        Statement stmt(con);

        stmt.Execute(OCI_TEXT("SELECT 1 AS N, SYSTIMESTAMP AS T, TO_CLOB('x') AS C FROM dual"));
        auto rs = stmt.GetResultset();
        ASSERT_TRUE(rs.Next());

        Number n1 = rs.Get<Number>(0);
        Number n2 = rs.Get<Number>(0);
        ASSERT_EQ(n1.GetHandleControl(), n2.GetHandleControl());

        Timestamp t1 = rs.Get<Timestamp>(1);
        Timestamp t2 = rs.Get<Timestamp>(1);
        ASSERT_EQ(t1.GetHandleControl(), t2.GetHandleControl());

        Clob c1 = rs.Get<Clob>(2);
        Clob c2 = rs.Get<Clob>(2);
        ASSERT_EQ(c1.GetHandleControl(), c2.GetHandleControl());
    }

    TEST(TestHandleCpp, ResultsetGetter_NullColumn_ReturnsNullWithoutPin)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        Statement stmt(con);

        stmt.Execute(OCI_TEXT("SELECT CAST(NULL AS DATE) FROM dual"));
        auto rs = stmt.GetResultset();
        ASSERT_TRUE(rs.Next());

        Date d = rs.Get<Date>(0);
        ASSERT_TRUE(d.IsNull());
    }


    TEST(TestHandleCpp, ConcurrentEnvironmentChildChurn_ThenEnvironmentRelease_NullsSurvivors)
    {
        std::vector<Date> survivors;

        {
            Environment env(Environment::Default | Environment::Threaded);

            {
                std::vector<std::thread> workers;

                for (int t = 0; t < 4; ++t)
                {
                    workers.emplace_back([&env]
                    {
                        for (int i = 0; i < 20000; ++i)
                        {
                            Date d(env, true);
                        }
                    });
                }

                for (auto& w : workers)
                {
                    w.join();
                }
            }

            survivors.reserve(1000);

            for (int i = 0; i < 1000; ++i)
            {
                survivors.emplace_back(env, true);
            }
        }

        for (auto& d : survivors)
        {
            ASSERT_TRUE(d.IsNull());
        }
    }

    TEST(TestHandleCpp, ShardedEnvironmentChildren_CrossThreadDestroyAndCascade_AllShardsHandled)
    {
        /* the environment child list is sharded per creating thread: children
           created on many threads land in different shards, must unlink from
           their own shard when destroyed on another thread, and every shard
           must be cascaded when the environment dies */
        static constexpr int threadCount = 12;
        static constexpr int perThread = 500;

        std::vector<std::vector<Date> > created(threadCount);
        std::vector<Date> survivors;

        {
            Environment env(Environment::Default | Environment::Threaded);

            {
                std::vector<std::thread> workers;

                for (int t = 0; t < threadCount; ++t)
                {
                    workers.emplace_back([&env, &created, t]
                    {
                        created[t].reserve(perThread);

                        for (int i = 0; i < perThread; ++i)
                        {
                            created[t].emplace_back(env, true);
                        }
                    });
                }

                for (auto& w : workers)
                {
                    w.join();
                }
            }

            {
                /* destroy every other thread's half on a different thread than
                   the creating one, concurrently */
                std::vector<std::thread> destroyers;

                for (int t = 0; t < threadCount; ++t)
                {
                    destroyers.emplace_back([&created, t]
                    {
                        auto& victims = created[(t + 1) % threadCount];
                        victims.erase(victims.begin(), victims.begin() + perThread / 2);
                    });
                }

                for (auto& d : destroyers)
                {
                    d.join();
                }
            }

            for (auto& list : created)
            {
                ASSERT_EQ(list.size(), static_cast<std::size_t>(perThread - perThread / 2));

                for (auto& d : list)
                {
                    ASSERT_FALSE(d.IsNull());
                    survivors.push_back(std::move(d));
                }
            }

            created.clear();
        }

        ASSERT_EQ(survivors.size(), static_cast<std::size_t>(threadCount * (perThread - perThread / 2)));

        for (auto& d : survivors)
        {
            ASSERT_TRUE(d.IsNull());
        }
    }

    TEST(TestHandleCpp, ResultsetWithManyPinnedAndUnpinnedChildren_ReleaseOrderIndependent)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        Statement stmt(con);

        stmt.Execute(OCI_TEXT("SELECT SYSDATE AS D, SYSTIMESTAMP AS T, 1 AS N FROM dual"));
        auto rs = stmt.GetResultset();
        ASSERT_TRUE(rs.Next());

        Date heldDate = rs.Get<Date>(0);
        std::vector<Column> columns;
        std::vector<Date> dates;

        for (UInt32 i = 0; i < 3; ++i)
        {
            dates.push_back(rs.Get<Date>(0));
            columns.push_back(rs.GetColumn(i));
        }

        /* destroy the non-pinned column wrappers in reverse order, then the
           extra pinned date wrappers */
        columns.clear();
        dates.clear();

        rs = Resultset();

        ASSERT_TRUE(heldDate.IsNull());
    }
}

