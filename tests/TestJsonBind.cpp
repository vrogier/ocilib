#include "ocilib_tests.h"
#include "TestFeatures.h"

#include <cstring>

using namespace ocilib;

namespace
{
    OCI_Json* JsonFromText(OCI_Connection* conn, const OCI_Char* text)
    {
        OCI_Json* json = OCI_JsonCreate(conn);
        if (!json) return nullptr;
        if (!OCI_JsonLoadText(json, text, 0, OCI_JTV_ALLOW_ALL, OCI_JTE_DETECT))
        {
            OCI_JsonFree(json);
            return nullptr;
        }
        return json;
    }

    String GetJsonText(OCI_Json* json)
    {
        OCI_UInt32 len = 0;
        if (!OCI_JsonToText(json, nullptr, &len, 0))
        {
            ADD_FAILURE() << "OCI_JsonToText size query failed";
            return String();
        }

        OCI_Char* buffer = new OCI_Char[len + 1];
        OCI_UInt32 len2 = len + 1;
        if (!OCI_JsonToText(json, buffer, &len2, 0))
        {
            delete[] buffer;
            ADD_FAILURE() << "OCI_JsonToText failed";
            return String();
        }
        buffer[len2] = 0;

        String result(buffer);
        delete[] buffer;
        return result;
    }
}

namespace TestCApi
{
    TEST(TestJsonBind, BindJsonOnInsertThenFetch_ReturnsJson)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        ExecDML(OCI_TEXT("CREATE TABLE TestJson_CApiBind (id NUMBER, value JSON)"));

        auto env = GetEnvironment(nullptr);
        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto json = JsonFromText(conn, OCI_TEXT("{\"bound\":true}"));
        ASSERT_NE(nullptr, json);

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementPrepare(stmt, OCI_TEXT("INSERT INTO TestJson_CApiBind (id, value) VALUES (:id, :j)")));
        OCI_Int32 id = 1;
        ASSERT_NE(nullptr, OCI_StatementBindInt32(stmt, OCI_TEXT(":id"), &id, OCI_BDM_IN));
        ASSERT_NE(nullptr, OCI_StatementBindJson(stmt, OCI_TEXT(":j"), json, OCI_BDM_IN));
        ASSERT_TRUE(OCI_StatementExecutePrepared(stmt));
        ASSERT_TRUE(OCI_StatementFree(stmt));

        const auto stmt2 = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt2);
        ASSERT_TRUE(OCI_StatementPrepare(stmt2, OCI_TEXT("SELECT value FROM TestJson_CApiBind WHERE id = :id")));
        ASSERT_NE(nullptr, OCI_StatementBindInt32(stmt2, OCI_TEXT(":id"), &id, OCI_BDM_IN));
        ASSERT_TRUE(OCI_StatementExecutePrepared(stmt2));

        const auto rs = OCI_StatementGetResultset(stmt2);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        const auto fetched = OCI_ResultsetGetJson(rs, 0);
        ASSERT_NE(nullptr, fetched);
        const auto fetchedByName = OCI_ResultsetGetJsonByName(rs, OCI_TEXT("VALUE"));
        ASSERT_NE(nullptr, fetchedByName);

        String text = GetJsonText(fetched);
        ASSERT_NE(String::npos, text.find(OCI_TEXT("bound")));

        ASSERT_TRUE(OCI_StatementFree(stmt2));
        ASSERT_TRUE(OCI_JsonFree(json));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("DROP TABLE TestJson_CApiBind"));
    }
    TEST(TestJsonBind, BindJsonArray_InsertsRows)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        ExecDML(OCI_TEXT("CREATE TABLE TestJson_CApiBindArray (id NUMBER, value JSON)"));

        auto env = GetEnvironment(nullptr);
        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementPrepare(stmt, OCI_TEXT("INSERT INTO TestJson_CApiBindArray (id, value) VALUES (:id, :j)")));

        OCI_Int32 ids[2] = { 1, 2 };
        OCI_Json** jsons = OCI_JsonArrayCreate(conn, 2);
        ASSERT_NE(nullptr, jsons);

        ASSERT_TRUE(OCI_JsonLoadText(jsons[0], OCI_TEXT("{\"a\":1}"), 0, OCI_JTV_ALLOW_ALL, OCI_JTE_DETECT));
        ASSERT_TRUE(OCI_JsonLoadText(jsons[1], OCI_TEXT("{\"a\":2}"), 0, OCI_JTV_ALLOW_ALL, OCI_JTE_DETECT));

        ASSERT_TRUE(OCI_StatementBindArraySetSize(stmt, 2));
        ASSERT_NE(nullptr, OCI_StatementBindInt32Array(stmt, OCI_TEXT(":id"), ids, 0, OCI_BDM_IN));
        ASSERT_NE(nullptr, OCI_StatementBindJsonArray(stmt, OCI_TEXT(":j"), jsons, 0, OCI_BDM_IN));
        ASSERT_TRUE(OCI_StatementExecutePrepared(stmt));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_JsonArrayFree(jsons));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("DROP TABLE TestJson_CApiBindArray"));
    }
    TEST(TestJsonBind, RegisterJsonReturningInto_ReturnsJson)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);
        ExecDML(OCI_TEXT("CREATE TABLE TestJson_CApiRegister (id NUMBER, value JSON)"));
        ExecDML(OCI_TEXT("INSERT INTO TestJson_CApiRegister VALUES (1, '{\"x\":1}')"));

        auto env = GetEnvironment(nullptr);
        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto json = JsonFromText(conn, OCI_TEXT("{\"updated\":true}"));
        ASSERT_NE(nullptr, json);

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementPrepare(stmt, OCI_TEXT("UPDATE TestJson_CApiRegister SET value = :j WHERE id = :id RETURNING value INTO :out")));
        OCI_Int32 id = 1;
        ASSERT_NE(nullptr, OCI_StatementBindInt32(stmt, OCI_TEXT(":id"), &id, OCI_BDM_IN));
        ASSERT_NE(nullptr, OCI_StatementBindJson(stmt, OCI_TEXT(":j"), json, OCI_BDM_IN));
        ASSERT_TRUE(OCI_StatementRegisterJson(stmt, OCI_TEXT(":out")));
        ASSERT_TRUE(OCI_StatementExecutePrepared(stmt));

        const auto rs = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rs);
        ASSERT_TRUE(OCI_ResultsetFetchNext(rs));

        const auto out = OCI_ResultsetGetJson(rs, 0);
        ASSERT_NE(nullptr, out);

        String text = GetJsonText(out);
        ASSERT_NE(String::npos, text.find(OCI_TEXT("updated")));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_JsonFree(json));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("DROP TABLE TestJson_CApiRegister"));
    }
}
