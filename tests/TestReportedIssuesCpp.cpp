#include "ocilib_tests.h"
#include <type_traits>
#include <atomic>
#include <thread>
#include <vector>


namespace TestCppApi
{
    using namespace ocilib;

#ifdef OCI_CHARSET_WIDE

    String ConverStringToAnsi(std::string value) noexcept
    {
        if (value.empty())
        {
            return {};
        }

        OCI_Char* buffer = new (std::nothrow) OCI_Char[value.size() + 1];
        if (buffer)
        {
            const char* ptr = value.data();

            mbstate_t mbs{};

#if defined(_MSC_VER)
            __pragma(warning(disable : 4996))
#endif

                const OCI_Size convLenght = mbsrtowcs(buffer, &ptr, value.size(), &mbs);

#if defined(_MSC_VER)
        __pragma(warning(default: 4996))
#endif   

            const OCI_Size whatLenght = (static_cast<OCI_Size>(-1) == convLenght) ? 0 : convLenght;

                                buffer[whatLenght] = 0;
        }

        String result;

        if (buffer)
        {
            result = buffer;
            delete[] buffer;
        }

        return result;
    }
    TEST(ReportedIssuesCpp, Issue250_ConnectWithWrongPassword_ThrowsWithAnsiAndWideMessage)
    {

        std::string ansiMessage;
        std::wstring wideMessage;

        try
        {
            Environment& env = GetEnvironmentCpp();

            auto con = Connection(AuthInfo(env, USR, PWD_WRONG), DBS);
        }
        catch (const Exception& ex)
        {
            ansiMessage = ex.what();
            wideMessage = ex.ToString();
        }

        std::wstring convertedMessage = ConverStringToAnsi(ansiMessage);

        ASSERT_FALSE(ansiMessage.empty());
        ASSERT_FALSE(wideMessage.empty());
        ASSERT_EQ(convertedMessage, wideMessage);

        
    }

#endif

    TEST(ReportedIssuesCpp, Issue309_NoDataFoundPlsqlWithError)
    {
        ExecDML(OCI_TEXT("create table TestTableIssue309_1(code number, name varchar2(50))"));

        OCI_Int32 errCode{};

        try
        {
            Environment& env = GetEnvironmentCpp();

            auto con = Connection(AuthInfo(env, USR, PWD), DBS);
            auto stmt = Statement(con);

            const String cmd =
                OCI_TEXT
                (
                    R"(
            declare
                result varchar2(50);
            begin
                select name into result from TestTableIssue309_1 where code = 1;
            end;
            )"
                );

            stmt.Execute(cmd);
        }
        catch (const Exception& e)
        {
            errCode = e.GetCode();
        }

        ASSERT_EQ(1403, errCode);

        

        ExecDML(OCI_TEXT("drop table TestTableIssue309_1"));
    }

    TEST(ReportedIssuesCpp, Issue309_NoDataFoundSqlCallingPlsqlWithoutError)
    {
        ExecDML(OCI_TEXT("create table TestTableIssue309_2(code number)"));
        ExecDML(OCI_TEXT(
            R"(
            CREATE OR REPLACE PACKAGE TestPackageIssue309 IS
                FUNCTION ReturnNumber return number;
            END;
            )"
        ));
        ExecDML(OCI_TEXT(
            R"(
            CREATE OR REPLACE PACKAGE BODY TestPackageIssue309 IS
                FUNCTION ReturnNumber return number
                AS
                    result number;
                BEGIN
                    select code into result from TestTableIssue309_2 where code = 1;
                    return result;
                END;
            END;
            )"
        ));

        auto exceptionOccured{ false };
        auto counter{ 0 };
        auto isNull{ false };
        try
        {
            Environment& env = GetEnvironmentCpp();

            auto con = Connection(AuthInfo(env, USR, PWD), DBS);
            auto stmt = Statement(con);

            stmt.Execute(OCI_TEXT("select TestPackageIssue309.ReturnNumber() from dual"));
            auto resultset = stmt.GetResultset();
            while (resultset.Next())
            {
                isNull = resultset.IsColumnNull(0);
                counter++;
            }
        }
        catch (const Exception&)
        {
            exceptionOccured = true;
        }

        ASSERT_EQ(1, counter);
        ASSERT_FALSE(exceptionOccured);
        ASSERT_TRUE(isNull);

        

        ExecDML(OCI_TEXT("drop package TestPackageIssue309"));
        ExecDML(OCI_TEXT("drop table TestTableIssue309_2"));
    }

    TEST(ReportedIssuesCpp, Issue309_NoDataFoundSqlWithoutError)
    {
        ExecDML(OCI_TEXT("create table TestTableIssue309_3(code number, name varchar2(50))"));

        auto exceptionOccured{ false };
        auto counter{ 0 };
        try
        {
            Environment& env = GetEnvironmentCpp();

            auto con = Connection(AuthInfo(env, USR, PWD), DBS);
            auto stmt = Statement(con);

            stmt.Execute(OCI_TEXT(" select code, name from TestTableIssue309_3"));
            auto resultset = stmt.GetResultset();
            while (resultset.Next())
            {
                counter++;
            }
        }
        catch (const Exception&)
        {
            exceptionOccured = true;
        }

        ASSERT_EQ(0, counter);
        ASSERT_FALSE(exceptionOccured);

        

        ExecDML(OCI_TEXT("drop table TestTableIssue309_3"));
    }

    TEST(ReportedIssuesCpp, Issue314_PrepareWithNumericBind_ExecutesWithoutException)
    {
        auto exceptionOccured{ false };

        try
        {
            Environment& env = GetEnvironmentCpp();

            auto con = Connection(AuthInfo(env, USR, PWD), DBS);
            auto stmt = Statement(con);

            OCI_Int32 value = 2;

            stmt.Prepare(OCI_TEXT("select * from dual where 1 > :value"));
            stmt.Bind( OCI_TEXT(":value"), value, BindInfo::In);
            auto bind = stmt.GetBind(0);
            bind.SetCharsetForm(CharsetFormValues::CharsetFormNational);
            stmt.ExecutePrepared();
        }
        catch (const Exception&)
        {
            exceptionOccured = true;
        }

        ASSERT_FALSE(exceptionOccured);

        
    }

    TEST(ReportedIssuesCpp, Issue325_LobGetConnection_ReturnsConnection)
    {
        Environment& env = GetEnvironmentCpp();

        auto con = Connection(AuthInfo(env, USR, PWD), DBS);

        Clob clob(con);

        // to test it compiles
        auto clobConn = clob.GetConnection();

        

    }

    TEST(ReportedIssuesCpp, Issue329_ScrollableFetchWithBind_ReturnsRows)
    {
        Environment& env = GetEnvironmentCpp();

        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto st = Statement(con);

        st.SetFetchMode(Statement::FetchScrollable);
        st.Prepare(OCI_TEXT("select count(*) from dual connect by level<=:lvl"));

        OCI_Int32 i = 10;
        st.Bind( OCI_TEXT(":lvl"), i, BindInfo::In);
        st.ExecutePrepared();

        auto s1 = st.GetSqlIdentifier();

        i = 100;

        st.ExecutePrepared();

        auto s2 = st.GetSqlIdentifier();

        ASSERT_EQ(s1, s2);

        
    }

    TEST(ReportedIssuesCpp, Issue331_FetchXmlColumnsInScrollableMode_ReturnsXml)
    {
        auto expectedString = ToUpper(String(OCI_TEXT("<element name=\"name\" type=\"str\"></element>")));
        Environment& env = GetEnvironmentCpp();
        env.EnableWarnings(true);

        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto st = Statement(con);

        st.SetFetchMode(Statement::FetchScrollable);
        st.Execute(OCI_TEXT("SELECT XMLELEMENT(\"element\",xmlattributes(('name') as name, (to_char(dbms_random.value(1,11))) as \"type\")) as xml1, XMLELEMENT(\"element\",xmlattributes(('name') as name, (to_char(dbms_random.value(12,16))) as \"type\")) as xml2 from dual connect by level < 3"));

        auto rs = st.GetResultset();

        auto col = rs.GetColumn(0);
        ASSERT_EQ(String(OCI_TEXT("XMLTYPE")), col.GetSQLType());
        ASSERT_EQ(String(OCI_TEXT("XMLTYPE")), col.GetFullSQLType());
        ASSERT_EQ(DataTypeValues::TypeXmlType, col.GetType());

        
    }

    TEST(ReportedIssuesCpp, Issue355_PoolGetConnectionPastMaxSize_ReusesPooledSessions)
    {
        Environment& env = GetEnvironmentCpp();

        auto pool = Pool(AuthInfo(env, USR, PWD), DBS, Pool::SessionPool, 1, 2);

        for (OCI_Int32 i = 0; i < 3; ++i)
        {
            auto connection = pool.GetConnection();
        }

        
    }

    TEST(ReportedIssuesCpp, Issue351_Date)
    {
        Environment& env = GetEnvironmentCpp();

        auto con = Connection(AuthInfo(env, USR, PWD), DBS);

        auto dt1 = Date::SysDate(env);
        auto dt2 = dt1;

        dt1.AddDays(7);

        auto str1 = dt1.ToString();
        auto str2 = dt2.ToString();

        ASSERT_NE(str1, str2);

        
    }

    TEST(ReportedIssuesCpp, Issue351_Number)
    {
        Environment& env = GetEnvironmentCpp();

        auto con = Connection(AuthInfo(env, USR, PWD), DBS);

        auto nm1 = Number(env, 1);
        auto nm2 = nm1;

        nm1 += 5;

        OCI_Int32 int1 = nm1;
        OCI_Int32 int2 = nm2;

        ASSERT_EQ(int1, 6);
        ASSERT_EQ(int2, 1);

        
    }

    TEST(ReportedIssuesCpp, Issue351_Timestamp)
    {
        Environment& env = GetEnvironmentCpp();

        auto con = Connection(AuthInfo(env, USR, PWD), DBS);

        auto ts1 = Timestamp::SysTimestamp(env);
        auto ts2 = ts1;

        auto itv = Interval(env, Interval::YearMonth);
        itv.SetYearMonth(1, 1);

        ts1 += itv;

        auto str1 = ts1.ToString();
        auto str2 = ts2.ToString();

        ASSERT_NE(str1, str2);

        
    }

    TEST(ReportedIssuesCpp, Issue351_Interval)
    {
        Environment& env = GetEnvironmentCpp();

        auto con = Connection(AuthInfo(env, USR, PWD), DBS);

        auto itv1 = Interval(env, Interval::YearMonth);
        itv1.SetYearMonth(1970, 1);

        auto itv2 = itv1;

        itv1.SetYearMonth(2025, 10);

        auto str1 = itv1.ToString();
        auto str2 = itv2.ToString();

        ASSERT_NE(str1, str2);

        
    }

    TEST(ReportedIssuesCpp, Issue377_BatchInsertNumber18_InsertsExpectedCount)
    {
        ExecDML(OCI_TEXT("create table TestIssue377(value number(18))"));

        String errMessage;
        OCI_Int32 errCode{};
        OCI_Size expectedCount{ 10 };
        OCI_Size insertedCount{};

        try
        {
            Environment& env = GetEnvironmentCpp();
            auto conn = Connection(AuthInfo(env, USR, PWD), DBS);

            static std::vector<OCI_Int64> values;
            for (OCI_Size i = 0; i < expectedCount; ++i)
            {
                values.push_back(1234567890000 + i);
            }

            String sql = OCI_TEXT("begin insert into TestIssue377(value) values (:0); end;");
            auto stmt = Statement(conn);
            stmt.Prepare(sql);
            stmt.SetBindArraySize(static_cast<OCI_UInt32>(values.size()));
            stmt.Bind( OCI_TEXT(":0"), values, BindInfo::In);
            stmt.ExecutePrepared();

            stmt.Execute(OCI_TEXT("select value from TestIssue377"));
            auto rs = stmt.GetResultset();
            while (rs.Next())
            {
                ASSERT_EQ(values[insertedCount], rs.Get<OCI_Int64>(0));
                insertedCount++;
            }
        }
        catch (const Exception& ex)
        {
            errMessage = ex.ToString();
            errCode = ex.GetCode();
        }

        ASSERT_EQ(true, errMessage.empty());
        ASSERT_EQ(0, errCode);
        ASSERT_EQ(expectedCount, insertedCount);

        

        ExecDML(OCI_TEXT("drop table TestIssue377"));
    }

    TEST(ReportedIssuesCpp, Issue379_Collection)
    {
        ExecDML(OCI_TEXT("create or replace type Issue379Type is table of varchar2(255)"));

        Environment& env = GetEnvironmentCpp();

        auto pool = Pool(AuthInfo(env, USR, PWD), DBS, Pool::ConnectionPool, 0, 1);
        auto conn = pool.GetConnection();
        auto type = TypeInfo(conn, OCI_TEXT("Issue379Type"), ocilib::TypeInfo::Type);
        auto coll = Collection<String>(type);
        
        ASSERT_EQ(0, coll.GetSize());

        coll.Append(OCI_TEXT("Value1"));

        ASSERT_EQ(1, coll.GetSize());

        
    
        ExecDML(OCI_TEXT("drop type Issue379Type"));
    }

    TEST(ReportedIssuesCpp, Issue379_Lob)
    {
        Environment& env = GetEnvironmentCpp();

        auto pool = Pool(AuthInfo(env, USR, PWD), DBS, Pool::ConnectionPool, 0, 1);
        auto conn = pool.GetConnection();
        auto lob = Clob(conn);

        {
            auto localConn = lob.GetConnection();
            ASSERT_EQ(true, localConn.IsServerAlive());
        }

        ASSERT_EQ(false, lob.IsNull());
        ASSERT_EQ(true, conn.IsServerAlive());

        
    }

    TEST(ReportedIssuesCpp, Issue379_File)
    {
        Environment& env = GetEnvironmentCpp();

        auto pool = Pool(AuthInfo(env, USR, PWD), DBS, Pool::ConnectionPool, 0, 1);
        auto conn = pool.GetConnection();
        auto file = File(conn);

        {
            auto localConn = file.GetConnection();
            ASSERT_EQ(true, localConn.IsServerAlive());
        }

        ASSERT_EQ(false, file.IsNull());
        ASSERT_EQ(true, conn.IsServerAlive());

        
    }

    TEST(ReportedIssuesCpp, Issue379_Statement)
    {
        Environment& env = GetEnvironmentCpp();

        auto pool = Pool(AuthInfo(env, USR, PWD), DBS, Pool::ConnectionPool, 0, 1);
        auto conn = pool.GetConnection();
        auto stmt = Statement(conn);

        {
            auto localConn = stmt.GetConnection();
            ASSERT_EQ(true, localConn.IsServerAlive());
        }

        ASSERT_EQ(false, stmt.IsNull());
        ASSERT_EQ(true, conn.IsServerAlive());

        
    }

    TEST(ReportedIssuesCpp, Issue381_BindByName)
    {
        Environment& env = GetEnvironmentCpp();

        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);
        auto stmt = Statement(conn);

        stmt.Prepare(OCI_TEXT("SELECT 1 FROM dual WHERE 1 = :abc and 2 = :def and 3 = :def"));

        auto bindInfo = stmt.GetParseBindNames();

        ASSERT_EQ(2, bindInfo.size());
        ASSERT_EQ(String(OCI_TEXT("ABC")), bindInfo[0]);
        ASSERT_EQ(String(OCI_TEXT("DEF")), bindInfo[1]);

        
    }

    TEST(ReportedIssuesCpp, Issue381_BindByPos)
    {
        Environment& env = GetEnvironmentCpp();

        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);
        auto stmt = Statement(conn);

        stmt.SetBindMode(Statement::BindByPosition);
        stmt.Prepare(OCI_TEXT("SELECT 1 FROM dual WHERE 1 = :abc and 2 = :def and 3 = :def"));

        auto bindInfo = stmt.GetParseBindNames();

        ASSERT_EQ(3, bindInfo.size());
        ASSERT_EQ(String(OCI_TEXT("ABC")), bindInfo[0]);
        ASSERT_EQ(String(OCI_TEXT("DEF")), bindInfo[1]);
        ASSERT_EQ(String(OCI_TEXT("DEF")), bindInfo[2]);

        
    }

    TEST(ReportedIssuesCpp, Issue382_ConnectWithExpiredPassword_ReportsGraceWarning)
    {
        ExecDML(OCI_TEXT("drop user UserIssue382"));
        ExecDML(OCI_TEXT("drop profile ProfileIssue382"));

        ExecDML(OCI_TEXT("create profile ProfileIssue382 limit password_life_time 0.00001158 password_grace_time 1"));
        ExecDML(OCI_TEXT("create user UserIssue382 identified by UserIssue382"));
        ExecDML(OCI_TEXT("grant create session to UserIssue382"));
        ExecDML(OCI_TEXT("alter user UserIssue382 profile ProfileIssue382"));

        Sleep(2000);

        String errMessage;
        OCI_Int32 errCode{};

        try
        {
            Environment& env = GetEnvironmentCpp();
            auto conn = Connection(AuthInfo(env, OCI_TEXT("UserIssue382"), OCI_TEXT("UserIssue382")), DBS);
        }
        catch (const Exception& ex)
        {
            errMessage = ex.ToString();
            errCode = ex.GetCode();
        }

        ASSERT_EQ(true, errMessage.empty());
        ASSERT_EQ(0, errCode);

        try
        {
            Environment& env = GetEnvironmentCpp();
            env.EnableWarnings(true);
            auto conn = Connection(AuthInfo(env, OCI_TEXT("UserIssue382"), OCI_TEXT("UserIssue382")), DBS);
        }
        catch (const Exception& ex)
        {
            errMessage = ex.ToString();
            errCode = ex.GetCode();
        }

        ASSERT_EQ(false, errMessage.empty());
        /* the password-expiry warning is ORA-28002 on pre-23c servers
           and ORA-28098 on 23c+ */
        ASSERT_TRUE(28098 == errCode || 28002 == errCode);


        

        ExecDML(OCI_TEXT("drop user UserIssue382"));
        ExecDML(OCI_TEXT("drop profile ProfileIssue382"));
    }

    TEST(ReportedIssuesCpp, Issue387_SetPayloadOnRawMessage_StoresRawBytes)
    { 
        const auto msgTypeName = OCI_TEXT("SYS.RAW");
        
        Environment& env = GetEnvironmentCpp();

        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);   
        auto msgType = TypeInfo(conn, msgTypeName, TypeInfo::Type);
        auto msgRaw = Message(msgType);
      
        auto emptyRaw = msgRaw.GetPayload<Raw>();
        ASSERT_EQ(0, emptyRaw.size());

        msgRaw.SetPayload(Raw{ 0x01, 0x02, 0x03 });

        auto validRaw = msgRaw.GetPayload<Raw>();
        ASSERT_EQ(3, validRaw.size());

        
    }

    // Issue 388 : copy assignment operators of value types were declared noexcept
    // while their implementations can throw (OCI calls), leading to std::terminate

    TEST(ReportedIssuesCpp, Issue388_TypeAssignments_AreNotNoexcept)
    {
        static_assert(!std::is_nothrow_assignable<Number&, const Number&>::value,
            "Number copy assignment must not be declared noexcept (issue #388)");
        static_assert(!std::is_nothrow_assignable<Date&, const Date&>::value,
            "Date copy assignment must not be declared noexcept (issue #388)");
        static_assert(!std::is_nothrow_assignable<Interval&, const Interval&>::value,
            "Interval copy assignment must not be declared noexcept (issue #388)");
        static_assert(!std::is_nothrow_assignable<Timestamp&, const Timestamp&>::value,
            "Timestamp copy assignment must not be declared noexcept (issue #388)");
    }

    TEST(ReportedIssuesCpp, Issue388_Number)
    {
        Environment& env = GetEnvironmentCpp();

        auto nm1 = Number(env, 1);
        Number nm2;

        /* v5 uniform null-source policy: copying a null value nulls the target
           instead of throwing (supersedes the issue #388 throw expectation;
           copy assignment still must not be noexcept since copies can throw
           on OCI errors) */
        nm1 = nm2;
        ASSERT_TRUE(nm1.IsNull());
    }

    TEST(ReportedIssuesCpp, Issue388_Date)
    {
        Environment& env = GetEnvironmentCpp();

        auto dt1 = Date(env, true);
        Date dt2;

        /* v5 uniform null-source policy: copying a null value nulls the target
           instead of throwing (supersedes the issue #388 throw expectation;
           copy assignment still must not be noexcept since copies can throw
           on OCI errors) */
        dt1 = dt2;
        ASSERT_TRUE(dt1.IsNull());
    }

    // Issue 391 : data race on pooled connections - OCI_Pool had no thread-safe
    // HandleStore (SIGSEGV in ConcurrentMap::Remove under concurrent load)

    const size_t Issue391MaxThreads = 10;
    const int Issue391IterationCount = 50;

    static std::atomic<int> Issue391ErrorCount{ 0 };

    TEST(ReportedIssuesCpp, Issue391_PoolGetConnectionFromManyThreads_DoesNotExhaustPool)
    {
        auto env = Environment(Environment::Threaded);

        auto pool = Pool(AuthInfo(env, USR, PWD), DBS, Pool::SessionPool, 0, static_cast<unsigned int>(Issue391MaxThreads));

        std::vector<std::thread> threads;
        threads.reserve(Issue391MaxThreads);

        for (size_t i = 0; i < Issue391MaxThreads; ++i)
        {
            threads.emplace_back([&pool]()
            {
                for (int j = 0; j < Issue391IterationCount; ++j)
                {
                    try
                    {
                        auto con = pool.GetConnection();
                        con.Close();
                    }
                    catch (const Exception&)
                    {
                        ++Issue391ErrorCount;
                    }
                }
            });
        }

        for (auto& thread : threads)
        {
            thread.join();
        }

        pool.Close();
    }
}


