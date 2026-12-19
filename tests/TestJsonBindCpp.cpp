#include "ocilib_tests.h"
#include "TestFeatures.h"

#include <cstring>

using namespace ocilib;

namespace TestCppApi
{

    static Json MakeJson(const Connection& con, const String& text)
    {
        auto json = Json(con);
        json.FromString(text);
        return json;
    }

    TEST(TestJsonBindCpp, BindJsonOnInsertThenFetch_ReturnsJson)
    {
        ExecDML(OCI_TEXT("CREATE TABLE TestJson_CppBind (id NUMBER, value JSON)"));

        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_JSON);

        auto json = MakeJson(con, OCI_TEXT("{\"cpp\":true}"));

        auto stmt = Statement(con);
        stmt.Prepare(OCI_TEXT("INSERT INTO TestJson_CppBind (id, value) VALUES (:id, :j)"));
        OCI_Int32 id = 1;
        stmt.Bind(OCI_TEXT(":id"), id, BindInfo::In);
        stmt.Bind(OCI_TEXT(":j"), json, BindInfo::In);
        stmt.ExecutePrepared();

        stmt.Prepare(OCI_TEXT("SELECT value FROM TestJson_CppBind WHERE id = :id"));
        stmt.Bind(OCI_TEXT(":id"), id, BindInfo::In);
        stmt.ExecutePrepared();

        auto rs = stmt.GetResultset();
        ASSERT_TRUE(rs.Next());

        auto fetched = rs.Get<Json>(0);
        ASSERT_FALSE(fetched.IsNull());
        ASSERT_NE(String::npos, fetched.ToString().find(OCI_TEXT("cpp")));

        auto fetchedByName = rs.Get<Json>(OCI_TEXT("VALUE"));
        ASSERT_FALSE(fetchedByName.IsNull());

        ExecDML(OCI_TEXT("DROP TABLE TestJson_CppBind"));
    }
    TEST(TestJsonBindCpp, BindJsonArray_InsertsRows)
    {
        ExecDML(OCI_TEXT("CREATE TABLE TestJson_CppBindArray (id NUMBER, value JSON)"));

        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_JSON);

        static std::vector<OCI_Int32> ids = { 1, 2 };
        static std::vector<Json> jsons;
        jsons.emplace_back(con);
        jsons.back().FromString(OCI_TEXT("{\"a\":1}"));
        jsons.emplace_back(con);
        jsons.back().FromString(OCI_TEXT("{\"a\":2}"));

        auto stmt = Statement(con);
        stmt.Prepare(OCI_TEXT("INSERT INTO TestJson_CppBindArray (id, value) VALUES (:id, :j)"));
        stmt.SetBindArraySize(2);
        stmt.Bind(OCI_TEXT(":id"), ids, BindInfo::In);
        stmt.Bind(OCI_TEXT(":j"), jsons, BindInfo::In);
        stmt.ExecutePrepared();

        ExecDML(OCI_TEXT("DROP TABLE TestJson_CppBindArray"));
    }
    TEST(TestJsonBindCpp, RegisterJsonReturningInto_ReturnsJson)
    {
        ExecDML(OCI_TEXT("CREATE TABLE TestJson_CppRegister (id NUMBER, value JSON)"));
        ExecDML(OCI_TEXT("INSERT INTO TestJson_CppRegister VALUES (1, '{\"x\":1}')"));

        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_JSON);

        auto json = MakeJson(con, OCI_TEXT("{\"updated\":true}"));

        auto stmt = Statement(con);
        stmt.Prepare(OCI_TEXT("UPDATE TestJson_CppRegister SET value = :j WHERE id = :id RETURNING value INTO :out"));
        OCI_Int32 id = 1;
        stmt.Bind(OCI_TEXT(":id"), id, BindInfo::In);
        stmt.Bind(OCI_TEXT(":j"), json, BindInfo::In);
        stmt.Register<Json>(OCI_TEXT(":out"));
        stmt.ExecutePrepared();

        auto rs = stmt.GetResultset();
        ASSERT_TRUE(rs.Next());

        auto out = rs.Get<Json>(0);
        ASSERT_FALSE(out.IsNull());
        ASSERT_NE(String::npos, out.ToString().find(OCI_TEXT("updated")));

        ExecDML(OCI_TEXT("DROP TABLE TestJson_CppRegister"));
    }

    TEST(TestJsonBindCpp, CloneFetchedJsonBeforeOwnerEnds_NodesRemainUsable)
    {
        ExecDML(OCI_TEXT("CREATE TABLE TestJson_CppCloneLife (id NUMBER, value JSON)"));
        ExecDML(OCI_TEXT("INSERT INTO TestJson_CppCloneLife VALUES (1, '{\"name\":\"kept\"}')"));

        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        SKIP_IF_FEATURE_UNAVAILABLE(env, &con, OCI_FEATURE_JSON);

        Json clone;

        {
            auto stmt = Statement(con);
            stmt.Execute(OCI_TEXT("SELECT value FROM TestJson_CppCloneLife WHERE id = 1"));

            auto rs = stmt.GetResultset();
            ASSERT_TRUE(rs.Next());

            auto fetched = rs.Get<Json>(0);

            {
                auto root = fetched.GetRoot();
                auto name = root.GetField(OCI_TEXT("name"));
                ASSERT_EQ(String(OCI_TEXT("kept")), name.GetString());
            }

            clone = fetched.Clone();
        }

        auto root = clone.GetRoot();
        auto name = root.GetField(OCI_TEXT("name"));
        EXPECT_EQ(String(OCI_TEXT("kept")), name.GetString());

        ExecDML(OCI_TEXT("DROP TABLE TestJson_CppCloneLife"));
    }
}
