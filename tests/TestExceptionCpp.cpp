#include "ocilib_tests.h"

#include <clocale>
#include <cstring>
#include <cwchar>
#include <exception>
#include <type_traits>
#include <vector>

namespace TestCppApi
{
    using namespace ocilib;

    static String WhatAsString(const Exception& ex)
    {
        const char* value = ex.what();

        if (!value)
        {
            return String{};
        }

#if defined(OCI_CHARSET_WIDE)

        const size_t valueLength = strlen(value);
        String result(valueLength, L'\0');

        const char* ptr = value;
        mbstate_t state{};

#if defined(_MSC_VER)
        __pragma(warning(disable : 4996))
#endif

        const size_t convertedLength = mbsrtowcs(&result[0], &ptr, valueLength, &state);

#if defined(_MSC_VER)
        __pragma(warning(default : 4996))
#endif

        result.resize(static_cast<size_t>(-1) == convertedLength ? 0 : convertedLength);

        return result;

#else

        return String(value);

#endif
    }

    TEST(TestExceptionCpp, InspectOnThrownException_ExposesDetails)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);

        auto stmt = Statement(con);
        stmt.Prepare(OCI_TEXT("select * from non_existent_table_for_cpp_exception"));

        try
        {
            stmt.ExecutePrepared();
            FAIL() << "Expected an exception";
        }
        catch (const Exception& ex)
        {
            ASSERT_NE(nullptr, ex.what());
            ASSERT_EQ(Exception::OracleError, ex.GetCategory());
            ASSERT_EQ(942, ex.GetCode());
            ASSERT_FALSE(ex.GetStatement().IsNull());
            ASSERT_FALSE(ex.GetConnection().IsNull());
            ASSERT_EQ(-1, ex.GetRow());

            ASSERT_EQ(0u, ex.GetMessage().find(OCI_TEXT("ORA-")));
            ASSERT_TRUE(ex.GetMessage().find(OCI_TEXT("ORA-00942")) != String::npos);
            ASSERT_EQ(0u, ex.ToString().find(OCI_TEXT("Error occurred at ")));
            ASSERT_TRUE(ex.ToString().size() >= ex.GetMessage().size());
            ASSERT_EQ(ex.GetMessage(), ex.ToString().substr(ex.ToString().size() - ex.GetMessage().size()));
            ASSERT_EQ(ex.ToString(), WhatAsString(ex));

            auto ex2 = ex;
            auto ex3 = ex;
            ex2 = ex3;
            ASSERT_EQ(ex.GetMessage(), ex2.GetMessage());
            ASSERT_EQ(ex.ToString(), ex2.ToString());
            ASSERT_EQ(ex.GetCategory(), ex2.GetCategory());
            ASSERT_EQ(ex.GetCode(), ex2.GetCode());
        }
    }

    TEST(TestExceptionCpp, OcilibError_ExposesPrefixedSourceAndComposedDiagnostic)
    {
        Environment& env = GetEnvironmentCpp();
        (void)env;

        try
        {
            Connection con;
            con.PingServer();
            FAIL() << "Expected an exception";
        }
        catch (const Exception& ex)
        {
            ASSERT_EQ(Exception::OcilibError, ex.GetCategory());
            ASSERT_EQ(OCI_ERR_NULL_POINTER, ex.GetCode());

            OCI_Char prefixBuffer[32];
            osprintf(prefixBuffer, OCI_TEXT("LIB-%05u: "), static_cast<unsigned int>(ex.GetCode()));
            const String prefix(prefixBuffer);

            ASSERT_EQ(String(OCI_TEXT("LIB-00007: ")), prefix);
            ASSERT_EQ(prefix, ex.GetMessage().substr(0, prefix.size()));
            ASSERT_GT(ex.GetMessage().size(), prefix.size());
            ASSERT_EQ(0u, ex.ToString().find(OCI_TEXT("Error occurred at ")));
            ASSERT_TRUE(ex.ToString().size() >= ex.GetMessage().size());
            ASSERT_EQ(ex.GetMessage(), ex.ToString().substr(ex.ToString().size() - ex.GetMessage().size()));
            ASSERT_EQ(ex.ToString(), WhatAsString(ex));
        }
    }

    static_assert(std::is_nothrow_copy_constructible<Exception>::value, "Exception copy construction must not throw");
    static_assert(std::is_nothrow_copy_assignable<Exception>::value, "Exception copy assignment must not throw");
    static_assert(std::is_nothrow_destructible<Exception>::value, "Exception destruction must not throw");

    static const OCI_Char* const InvalidSql = OCI_TEXT("select * from non_existent_table_for_cpp_exception");

    static void AssertOra942Details(const Exception& ex)
    {
        ASSERT_EQ(Exception::OracleError, ex.GetCategory());
        ASSERT_EQ(942, ex.GetCode());
        ASSERT_EQ(-1, ex.GetRow());
        ASSERT_TRUE(ex.GetMessage().find(OCI_TEXT("ORA-00942")) != String::npos);
        ASSERT_EQ(0u, ex.ToString().find(OCI_TEXT("Error occurred at ")));
        ASSERT_NE(nullptr, ex.what());
        ASSERT_EQ(ex.ToString(), WhatAsString(ex));
    }

    TEST(TestExceptionCpp, SourceDestroyedBeforeCatch_AccessorsReturnNull)
    {
        Environment& env = GetEnvironmentCpp();

        try
        {
            auto con = Connection(AuthInfo(env, USR, PWD), DBS);
            auto stmt = Statement(con);

            stmt.Execute(InvalidSql);
            FAIL() << "Expected an exception";
        }
        catch (const Exception& ex)
        {
            ASSERT_TRUE(ex.GetStatement().IsNull());
            ASSERT_TRUE(ex.GetConnection().IsNull());

            AssertOra942Details(ex);
        }
    }

    TEST(TestExceptionCpp, StatementDestroyedConnectionAlive_OnlyStatementIsNull)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);

        try
        {
            auto stmt = Statement(con);

            stmt.Execute(InvalidSql);
            FAIL() << "Expected an exception";
        }
        catch (const Exception& ex)
        {
            ASSERT_TRUE(ex.GetStatement().IsNull());

            auto source = ex.GetConnection();
            ASSERT_FALSE(source.IsNull());
            ASSERT_TRUE(source.IsServerAlive());

            AssertOra942Details(ex);
        }
    }

    TEST(TestExceptionCpp, SourceAliveAtCatch_ReturnedWrappersAreUsable)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto stmt = Statement(con);

        try
        {
            stmt.Execute(InvalidSql);
            FAIL() << "Expected an exception";
        }
        catch (const Exception& ex)
        {
            auto sourceStatement = ex.GetStatement();
            ASSERT_FALSE(sourceStatement.IsNull());
            ASSERT_EQ(String(InvalidSql), sourceStatement.GetSql());
            ASSERT_EQ(stmt.GetSqlErrorPos(), sourceStatement.GetSqlErrorPos());

            auto sourceConnection = ex.GetConnection();
            ASSERT_FALSE(sourceConnection.IsNull());
            ASSERT_TRUE(sourceConnection.IsServerAlive());
        }

        ASSERT_TRUE(con.IsServerAlive());
        stmt.Execute(OCI_TEXT("select 1 from dual"));
    }

    TEST(TestExceptionCpp, AddressReuse_DoesNotResurrectSource)
    {
        Environment& env = GetEnvironmentCpp();
        std::vector<Exception> caught;

        try
        {
            auto con = Connection(AuthInfo(env, USR, PWD), DBS);
            auto stmt = Statement(con);

            stmt.Execute(InvalidSql);
            FAIL() << "Expected an exception";
        }
        catch (const Exception& ex)
        {
            caught.push_back(ex);
        }

        ASSERT_EQ(1u, caught.size());

        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto stmt = Statement(con);
        stmt.Execute(OCI_TEXT("select 1 from dual"));

        ASSERT_TRUE(caught[0].GetStatement().IsNull());
        ASSERT_TRUE(caught[0].GetConnection().IsNull());
    }

    TEST(TestExceptionCpp, CopyOutlivesOriginal_KeepsTexts)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto stmt = Statement(con);

        std::vector<Exception> caught;
        std::exception_ptr pending;
        String message;
        String fullMessage;

        try
        {
            stmt.Execute(InvalidSql);
            FAIL() << "Expected an exception";
        }
        catch (const Exception& ex)
        {
            message = ex.GetMessage();
            fullMessage = ex.ToString();

            caught.push_back(ex);
            pending = std::current_exception();
        }

        ASSERT_EQ(1u, caught.size());
        ASSERT_FALSE(message.empty());
        ASSERT_EQ(message, caught[0].GetMessage());
        ASSERT_EQ(fullMessage, caught[0].ToString());
        ASSERT_EQ(fullMessage, WhatAsString(caught[0]));
        ASSERT_FALSE(caught[0].GetStatement().IsNull());

        try
        {
            std::rethrow_exception(pending);
        }
        catch (const Exception& ex)
        {
            ASSERT_EQ(message, ex.GetMessage());
            ASSERT_EQ(fullMessage, ex.ToString());
            ASSERT_EQ(942, ex.GetCode());
            ASSERT_FALSE(ex.GetConnection().IsNull());
        }
    }

    TEST(TestExceptionCpp, DedicatedEnvironmentDestroyedBeforeInspection_IsSafe)
    {
        std::vector<Exception> caught;

        {
            auto env = Environment(Environment::Default | Environment::Threaded, HOME ? HOME : OCI_TEXT(""));

            try
            {
                auto con = Connection(AuthInfo(env, USR, PWD), DBS);
                auto stmt = Statement(con);

                stmt.Execute(InvalidSql);
                FAIL() << "Expected an exception";
            }
            catch (const Exception& ex)
            {
                caught.push_back(ex);
            }
        }

        ASSERT_EQ(1u, caught.size());
        ASSERT_TRUE(caught[0].GetStatement().IsNull());
        ASSERT_TRUE(caught[0].GetConnection().IsNull());

        AssertOra942Details(caught[0]);
    }

    TEST(TestExceptionCpp, ErrorRaisedOnResultset_ReportsOwningStatement)
    {
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto stmt = Statement(con);

        stmt.Execute(OCI_TEXT("select 1 from dual"));
        auto rs = stmt.GetResultset();
        ASSERT_TRUE(rs.Next());

        try
        {
            (void)rs.Get<OCI_Int32>(99);
            FAIL() << "Expected an exception";
        }
        catch (const Exception& ex)
        {
            ASSERT_EQ(Exception::OcilibError, ex.GetCategory());

            auto sourceStatement = ex.GetStatement();
            ASSERT_FALSE(sourceStatement.IsNull());
            ASSERT_EQ(stmt.GetSql(), sourceStatement.GetSql());

            ASSERT_FALSE(ex.GetConnection().IsNull());
        }
    }

#if defined(OCI_CHARSET_WIDE)

    TEST(TestExceptionCpp, WhatWithMultiByteMessage_IsNotTruncated)
    {
        const char* current = setlocale(LC_CTYPE, nullptr);
        const std::string previousLocale = current ? current : "C";

        if (!setlocale(LC_CTYPE, ".UTF8"))
        {
            /* no UTF-8 locale on this platform: nothing to verify */
            return;
        }

        String fullMessage;
        String convertedWhat;

        try
        {
            Environment& env = GetEnvironmentCpp();
            auto con = Connection(AuthInfo(env, USR, PWD), DBS);
            auto stmt = Statement(con);

            stmt.Execute(OCI_TEXT("begin raise_application_error(-20001, unistr('\\00e9t\\00e9 \\00e7a \\00e0 l''\\0153uvre')); end;"));
        }
        catch (const Exception& ex)
        {
            fullMessage = ex.ToString();
            convertedWhat = WhatAsString(ex);
        }

        setlocale(LC_CTYPE, previousLocale.c_str());

        ASSERT_TRUE(fullMessage.find(L"\u00e9t\u00e9 \u00e7a \u00e0 l'\u0153uvre") != String::npos);
        ASSERT_EQ(fullMessage, convertedWhat);
    }

#endif

    TEST(TestExceptionCpp, BatchErrors_CarrySourceStatement)
    {
        ExecDML(OCI_TEXT("drop table TestExceptionCpp_Batch"));
        ExecDML(OCI_TEXT("create table TestExceptionCpp_Batch (id int, val varchar2(50))"));

        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);

        std::vector<Exception> errors;

        {
            auto stmt = Statement(con);

            static std::vector<OCI_Int32> ids = { 1, 2, 3 };
            static std::vector<String> vals = { String(OCI_TEXT("ok-first")), String(OCI_TEXT("this-middle-element-is-way-too-long")), String(OCI_TEXT("ok-last")) };

            stmt.Prepare(OCI_TEXT("insert into TestExceptionCpp_Batch values (:id, :val)"));
            stmt.SetBindArraySize(static_cast<OCI_UInt32>(ids.size()));
            stmt.Bind(OCI_TEXT(":id"), ids, BindInfo::In);
            stmt.Bind(OCI_TEXT(":val"), vals, 10u, BindInfo::In);
            stmt.ExecutePrepared();

            errors = stmt.GetBatchErrors();
            ASSERT_EQ(1u, errors.size());
            ASSERT_EQ(1, errors[0].GetRow());
            ASSERT_FALSE(errors[0].GetMessage().empty());

            auto source = errors[0].GetStatement();
            ASSERT_FALSE(source.IsNull());
            ASSERT_EQ(stmt.GetSql(), source.GetSql());
        }

        ASSERT_TRUE(errors[0].GetStatement().IsNull());
        ASSERT_FALSE(errors[0].GetConnection().IsNull());
        ASSERT_FALSE(errors[0].GetMessage().empty());

        con.Rollback();

        ExecDML(OCI_TEXT("drop table TestExceptionCpp_Batch"));
    }
}
