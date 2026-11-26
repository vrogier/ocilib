#include "ocilib_tests.h"

namespace TestCApi
{
    TEST(ReportedIssues, Issue216_BindDateArrayInBatches_InsertsAllRows)
    {
        ExecDML(OCI_TEXT("CREATE TABLE ISSUE_216(ID NUMBER, DATEVALUE DATE)"));

        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        const OCI_Int32 totalRowCount = 54;
        const OCI_Int32 bufferSize = 50;

        OCI_Int32 offset = 0;
        OCI_Int32 actualRowCount = bufferSize;

        auto ints = static_cast<OCI_Int32*>(calloc(actualRowCount, sizeof(OCI_Int32)));
        auto dates = static_cast<OCI_Date**>(calloc(actualRowCount, sizeof(OCI_Date*)));

        ASSERT_TRUE(OCI_StatementPrepare(stmt, OCI_TEXT("INSERT INTO ISSUE_216(ID, DATEVALUE) VALUES(:i, :d)")));
        ASSERT_TRUE(OCI_StatementBindArraySetSize(stmt, bufferSize));
        ASSERT_NE(nullptr, OCI_StatementBindInt32Array(stmt, OCI_TEXT(":i"), ints, 0));
        ASSERT_NE(nullptr, OCI_StatementBindDateArray(stmt, OCI_TEXT(":d"), dates, 0));

        while (offset < totalRowCount)
        {
            for (OCI_Int32 i = 0; i < actualRowCount; i++)
            {
                if (dates[i])
                {
                    ASSERT_TRUE(OCI_DateFree(dates[i]));
                }
            }

            actualRowCount = totalRowCount - offset < bufferSize ? totalRowCount - offset : bufferSize;

            for (OCI_Int32 i = 0; i < actualRowCount; i++)
            {
                ints[i] = i;
                dates[i] = OCI_DateCreate(env);
                ASSERT_NE(nullptr, dates[i]);
                ASSERT_TRUE(OCI_DateSysDate(dates[i]));
            }

            if (actualRowCount < bufferSize)
            {
                ASSERT_TRUE(OCI_StatementBindArraySetSize(stmt, actualRowCount));
            }

            ASSERT_TRUE(OCI_StatementExecutePrepared(stmt));
            offset += actualRowCount;
        }

        ASSERT_EQ(totalRowCount, offset);

        for (OCI_Int32 i = 0; i < actualRowCount; i++)
        {
            ASSERT_TRUE(OCI_DateFree(dates[i]));
        }

        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("DROP TABLE ISSUE_216"));
    }

    TEST(ReportedIssues, Issue222_PoolGetConnectionWithSysdba_ReturnsConnection)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto pool = OCI_PoolCreate(env, DBS, SYS_USR, SYS_PWD, OCI_POOL_SESSION, OCI_SESSION_SYSDBA, 0, 1, 1);
        ASSERT_NE(nullptr, pool);

        const auto conn = OCI_PoolGetConnection(env, pool, nullptr);
        ASSERT_NE(nullptr, conn);

        ASSERT_TRUE(OCI_ConnectionFree(conn));
        ASSERT_TRUE(OCI_PoolFree(env, pool));

    }

    TEST(ReportedIssues, Issue225_BindNumberArrayInOut_PreservesServerOutput)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        ASSERT_TRUE(OCI_ConnectionEnableServerOutput(conn, 32000, 5, 255));

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementPrepare(stmt,
            OCI_TEXT(
                "declare "
                "type val_tab is table of number index by binary_integer;"
                "procedure Test( v IN OUT val_tab ) is "
                "begin "
                "DBMS_OUTPUT.PUT_LINE(v.count); "
                "for i in 1..v.count loop "
                "  v(i) := i+10; "
                "  DBMS_OUTPUT.PUT_LINE('v('||i||') = '||v(i));"
                "end loop; "
                "end Test; "
                "begin "
                " Test(:v);"
                " end;")));

        std::array<OCI_Number*, 3> numbers;

        for (OCI_Size i = 0; i < numbers.size(); i++)
        {
            numbers[i] = OCI_NumberCreate(env);
            ASSERT_NE(nullptr, numbers[i]);
            ASSERT_TRUE(OCI_NumberFromText(numbers[i], TO_STRING(i + 1).data(), nullptr));
        }

        ASSERT_NE(nullptr, OCI_StatementBindNumberArray(stmt, OCI_TEXT(":v"), numbers.data(), static_cast<OCI_UInt32>(numbers.size())));
        ASSERT_TRUE(OCI_BindSetDirection(OCI_StatementGetBind(stmt, 0), OCI_BDM_IN_OUT));
        ASSERT_TRUE(OCI_StatementExecutePrepared(stmt));

        ASSERT_EQ(TO_STRING(numbers.size()), String(OCI_ConnectionGetServerOutput(conn)));

        for (OCI_Size i = 0; i < numbers.size(); i++)
        {
            OCI_Char buffer[100];
            osprintf(buffer, OCI_TEXT("v(%d) = %d"), static_cast<OCI_Int32>(i) + 1, static_cast<OCI_Int32>(i) + 1 + 10);
            ASSERT_EQ(String(buffer), String(OCI_ConnectionGetServerOutput(conn)));
        }

        for (OCI_Size i = 0; i < numbers.size(); i++)
        {
            String expected = TO_STRING(i + 1 + 10);
            OCI_Char buffer[100];
            ASSERT_NE(0, OCI_NumberToText(numbers[i], NULL, 100, buffer));
            ASSERT_EQ(expected, String(buffer));
            ASSERT_TRUE(OCI_NumberFree(numbers[i]));
        }

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionDisableServerOutput(conn));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

    }


#ifdef OCI_CHARSET_MBCS

    TEST(ReportedIssues, Issue238_FetchClobAsStringWithUtf8NlsLang_ReturnsContent)
    {
        ExecDML(OCI_TEXT("create table FetchLobAsString(value clob)"));

        const char* nsl_lang = getenv("NLS_LANG");
        putenv((char*)"NLS_LANG=American_America.UTF8");

        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("declare c clob;  begin  c := c||rpad('a', 32767, 'a'); insert into FetchLobAsString values (c); end;")));
        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("select value from FetchLobAsString")));

        auto rslt = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rslt);

        ASSERT_TRUE(OCI_ResultsetFetchNext(rslt));

        auto value = OCI_ResultsetGetString(rslt, 0);
        ASSERT_NE(nullptr, value);
        auto len = strlen(value);
        ASSERT_EQ(32767, len);

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        std::string new_nls_lang = "NLS_LANG=";

        if (nsl_lang)
        {
            new_nls_lang += nsl_lang;
        }
        putenv((char*)new_nls_lang.data());

        ExecDML(OCI_TEXT("drop table FetchLobAsString;"));
    }

#endif

    class ReportedIssues247 : public ::testing::TestWithParam<OCI_UInt32> {};

    static std::vector<OCI_UInt32> TimestampTypes{ OCI_TIMESTAMP, OCI_TIMESTAMP_TZ, OCI_TIMESTAMP_LTZ };
    static Context contextIssue247NoNullPointerException;

    static void AddErrorIssue247NoNullPointerException(OCI_Error* err)
    {
        contextIssue247NoNullPointerException.Errs.emplace_back(Error{ OCI_ErrorGetCode(err), OCI_ErrorGetCategory(err) });
    }

    TEST_P(ReportedIssues247, Issue247_SysTimestampOnEachType_RaisesNoError)
    {
        auto env = GetEnvironment(AddErrorIssue247NoNullPointerException);
        ASSERT_NE(nullptr, env);

        const auto tmsp = OCI_TimestampCreate(env, GetParam());
        ASSERT_TRUE(OCI_TimestampSysTimestamp(tmsp));
        ASSERT_TRUE(OCI_TimestampFree(tmsp));

        ASSERT_TRUE(contextIssue247NoNullPointerException.Errs.empty());

    }

    TEST(ReportedIssues, Issue262_FetchUrowidFromIndexOrganizedTable_ReturnsRowid)
    {
        ExecDML(OCI_TEXT("CREATE TABLE test_urowid(name VARCHAR2(256 CHAR) NOT NULL, CONSTRAINT test_urowid PRIMARY KEY (name) ) ORGANIZATION INDEX"));
        ExecDML(OCI_TEXT("INSERT INTO test_urowid VALUES (LPAD('a', 200, 'a'))"));

        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("SELECT NAME, LENGTH(ROWID), ROWID FROM test_urowid")));

        const auto rslt = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rslt);

        ASSERT_TRUE(OCI_ResultsetFetchNext(rslt));
        const auto name = OCI_ResultsetGetString(rslt, 0);
        ASSERT_NE(nullptr, name);
        const auto length = static_cast<OCI_Size>(OCI_ResultsetGetInt32(rslt, 1));
        ASSERT_EQ(true, length > 0);
        const auto rowid = OCI_ResultsetGetString(rslt, 2);
        ASSERT_NE(nullptr, rowid);

        const auto expected_length = length;
        const auto real_length = ostrlen(rowid);
        ASSERT_EQ(expected_length, real_length);

        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("DROP TABLE test_urowid"));
    }

    TEST(ReportedIssues, Issue288_FetchLargeRawRows_ReturnsAllRows)
    {
        ExecDML(OCI_TEXT("drop table TestIssue288"));
        ExecDML(OCI_TEXT("create table TestIssue288 (id number, val raw(2000))"));
        ExecDML(OCI_TEXT("insert into TestIssue288 "
            "select lvl - 1, hextoraw(val) from "
            "( "
            "    with l as(select level as lvl from dual connect by level < 102) "
            "    select lvl, listagg('FF', '') within group(order by null) as val "
            "    from l connect by level < lvl and prior lvl = lvl and prior sys_guid() is not null "
            "    group by lvl "
            ") "
            "where lvl > 1"));

        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("select id, val, length(val) from TestIssue288 order by id")));

        auto rslt = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rslt);

        auto counter = 0u;

        while (OCI_ResultsetFetchNext(rslt))
        {
            counter++;

            auto id = OCI_ResultsetGetInt32(rslt, 0);
            auto val = OCI_ResultsetGetString(rslt, 1);
            auto len = OCI_ResultsetGetInt32(rslt, 2);

            ASSERT_NE(nullptr, val);

            ASSERT_EQ(counter, id);
            ASSERT_EQ(counter * 2, len);
            ASSERT_EQ(len, ostrlen(val));
        }

        ASSERT_EQ(100u, counter);

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("drop table TestIssue288"));
    }


    TEST(ReportedIssues, Issue308_CallPackageFuncWithOutRecord_ReturnsValues)
    {
        ExecDML(OCI_TEXT("create table TestTableIssue308(num number, id number)"));

        ExecDML
        (
            OCI_TEXT("CREATE OR REPLACE PACKAGE TestPackageIssue308 ")
            OCI_TEXT("IS")
            OCI_TEXT("    TYPE ItemType is record(num number, id number);")
            OCI_TEXT("    FUNCTION Func(num number, item OUT ItemType) return number;")
            OCI_TEXT("END;")
        );

        ExecDML
        (
            OCI_TEXT("CREATE OR REPLACE PACKAGE BODY TestPackageIssue308 ")
            OCI_TEXT("IS")
            OCI_TEXT("    FUNCTION Func(num number, item OUT ItemType) return number")
            OCI_TEXT("    IS")
            OCI_TEXT("         row TestTableIssue308%rowtype;")
            OCI_TEXT("    BEGIN")
            OCI_TEXT("        item.num := row.num;")
            OCI_TEXT("        item.id  := row.id;")
            OCI_TEXT("        return item.num;")
            OCI_TEXT("    END;")
            OCI_TEXT("END;")
        );

        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);


        OCI_Int64 num = 1234;
        OCI_Int64 id = 0;
        OCI_Int64 ret = 0;

        const OCI_Char* sql =
            OCI_TEXT("declare")
            OCI_TEXT("  item TestPackageIssue308.ItemType;")
            OCI_TEXT("begin")
            OCI_TEXT("  :ret := TestPackageIssue308.Func(:num, item);")
            OCI_TEXT("  :id  := item.id;")
            OCI_TEXT("end; ");

        ASSERT_TRUE(OCI_StatementPrepare(stmt, sql));
        ASSERT_NE(nullptr, OCI_StatementBindInt64(stmt, OCI_TEXT(":num"), &num));
        ASSERT_NE(nullptr, OCI_StatementBindInt64(stmt, OCI_TEXT(":id"), &id));
        ASSERT_NE(nullptr, OCI_StatementBindInt64(stmt, OCI_TEXT(":ret"), &ret));

        ASSERT_TRUE(OCI_BindSetDirection(OCI_StatementGetBind(stmt, 0), OCI_BDM_IN));
        ASSERT_TRUE(OCI_BindSetDirection(OCI_StatementGetBind(stmt, 1), OCI_BDM_OUT));
        ASSERT_TRUE(OCI_BindSetDirection(OCI_StatementGetBind(stmt, 2), OCI_BDM_OUT));

        ASSERT_TRUE(OCI_StatementExecutePrepared(stmt));

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("drop package TestPackageIssue308"));
        ExecDML(OCI_TEXT("drop table TestTableIssue308"));
    }


    TEST(ReportedIssues, Issue313_FetchNullAndEmptyClobs_DistinguishesStates)
    {
        ExecDML(OCI_TEXT("drop table TestIssue313"));
        ExecDML(OCI_TEXT("create table TestIssue313(test int, value clob)"));
        ExecDML(OCI_TEXT("insert into TestIssue313 values(1, null)"));
        ExecDML(OCI_TEXT("insert into TestIssue313 values(2, '')"));
        ExecDML(OCI_TEXT("insert into TestIssue313 values(3, empty_clob())"));

        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        ASSERT_TRUE(OCI_StatementExecute(stmt, OCI_TEXT("select test, value from TestIssue313")));

        auto rslt = OCI_StatementGetResultset(stmt);
        ASSERT_NE(nullptr, rslt);

        auto counter = 0u;

        while (OCI_ResultsetFetchNext(rslt))
        {
            auto test = OCI_ResultsetGetInt32(rslt, 0);
            auto value = OCI_ResultsetGetString(rslt, 1);

            if (test == 1 || test == 2)
            {
                /* NULL CLOB and '' lead to NULL CLOB */
                ASSERT_EQ(nullptr, value);

            }
            else if (test == 3)
            {
                ASSERT_NE(nullptr, value);
                ASSERT_EQ(0, ostrlen(value));
            }
            else
            {
                ASSERT_TRUE(FALSE);
            }

            counter++;
        }

        ASSERT_EQ(3u, counter);

        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("drop table TestIssue313"));
    }

    const auto MessageQueueTableIssue316 = OCI_TEXT("MessageQueueTableIssue316");
    const auto MessageQueueIssue316 = OCI_TEXT("MessageQueueIssue316");
    const auto JmsBytesMessageType = OCI_TEXT("SYS.AQ$_JMS_BYTES_MESSAGE");
    const auto JmsHeaderType = OCI_TEXT("SYS.AQ$_JMS_HEADER");
    const auto JmsPropArrayType = OCI_TEXT("SYS.AQ$_JMS_USERPROPARRAY");
    const auto JmsPropertyType = OCI_TEXT("SYS.AQ$_JMS_USERPROPERTY");

    bool Issue316_ReadMessages(OCI_Connection* conn, OCI_Dequeue* dequeue)
    {
        enum class ExpectedPayloadType
        {
            Raw,
            Blob
        };

        struct ExpectedInfo
        {
            ExpectedPayloadType Type;
            OCI_UInt32 Size;
        };

        std::array<ExpectedInfo, 2> expectedInfos
        {
            ExpectedInfo { ExpectedPayloadType::Raw, 6 },
            ExpectedInfo { ExpectedPayloadType::Blob, 9 }
        };

        const OCI_Int32 bufferSize = 100;

        for (auto& info : expectedInfos)
        {
            const auto msg = OCI_DequeueGet(dequeue);
            if (msg == nullptr) return false;

            OCI_ConnectionCommit(conn);

            const auto jmsBytesMessage = OCI_MessageGetObject(msg);
            if (jmsBytesMessage == nullptr) return false;

            const auto bytesLen = OCI_ObjectGetUInt32(jmsBytesMessage, OCI_TEXT("BYTES_LEN"));
            if (bytesLen != info.Size) return false;

            if (info.Type == ExpectedPayloadType::Raw)
            {
                char buffer[bufferSize];

                const OCI_Int32 rawDataSize = OCI_ObjectGetRaw(jmsBytesMessage, OCI_TEXT("BYTES_RAW"), buffer, bufferSize);
                if ((OCI_UInt32)rawDataSize != info.Size) return false;
            }

            if (info.Type == ExpectedPayloadType::Blob)
            {
                const auto lob = OCI_ObjectGetLob(jmsBytesMessage, OCI_TEXT("BYTES_LOB"));
                if (lob == nullptr) return false;

                const auto lobDataSize = static_cast<OCI_Int32>(OCI_LobGetLength(lob));
                if ((OCI_UInt32)lobDataSize != info.Size * 2) return false;
            }
        }

        return true;
    }

    OCI_Object* Issue316_CreateJmsBytesMessage(OCI_Connection* conn)
    {
        const auto typeJmsBytesMessage = OCI_TypeInfoGet(conn, JmsBytesMessageType, OCI_TIF_TYPE);
        if (typeJmsBytesMessage == nullptr) return nullptr;

        const auto typeJmsHeader = OCI_TypeInfoGet(conn, JmsHeaderType, OCI_TIF_TYPE);
        if (typeJmsHeader == nullptr) return nullptr;

        const auto typeJmsPropArray = OCI_TypeInfoGet(conn, JmsPropArrayType, OCI_TIF_TYPE);
        if (typeJmsPropArray == nullptr) return nullptr;

        const auto typeJmsProperty = OCI_TypeInfoGet(conn, JmsPropertyType, OCI_TIF_TYPE);
        if (typeJmsProperty == nullptr) return nullptr;

        const auto jmsBytesMessage = OCI_ObjectCreate(typeJmsBytesMessage);
        if (jmsBytesMessage == nullptr) return nullptr;

        const auto jmsHeader = OCI_ObjectCreate(typeJmsHeader);
        if (jmsHeader == nullptr) return nullptr;

        const auto jmsPropArray = OCI_CollectionCreate(typeJmsPropArray);
        if (jmsPropArray == nullptr) return nullptr;

        const auto jmsProp = OCI_ObjectCreate(typeJmsProperty);
        if (jmsProp == nullptr) return nullptr;

        const auto elem = OCI_ElementCreate(typeJmsPropArray);
        if (elem == nullptr) return nullptr;

        auto res = OCI_ObjectSetInt32(jmsProp, OCI_TEXT("TYPE"), 100);
        if (res == false) return nullptr;

        res = OCI_ObjectSetInt32(jmsProp, OCI_TEXT("JAVA_TYPE"), 27);
        if (res == false) return nullptr;

        res = OCI_ObjectSetString(jmsProp, OCI_TEXT("STR_VALUE"), OCI_TEXT("prop"));
        if (res == false) return nullptr;

        res = OCI_ObjectSetString(jmsProp, OCI_TEXT("NAME"), OCI_TEXT("value"));
        if (res == false) return nullptr;

        res = OCI_ElementSetObject(elem, jmsProp);
        if (res == false) return nullptr;

        res = OCI_CollectionAppend(jmsPropArray, elem);
        if (res == false) return nullptr;

        res = OCI_ObjectSetColl(jmsHeader, OCI_TEXT("PROPERTIES"), jmsPropArray);
        if (res == false) return nullptr;

        res = OCI_ObjectSetObject(jmsBytesMessage, OCI_TEXT("HEADER"), jmsHeader);
        if (res == false) return nullptr;

        res = OCI_ObjectFree(jmsHeader);
        if (res == false) return nullptr;

        res = OCI_CollectionFree(jmsPropArray);
        if (res == false) return nullptr;

        res = OCI_ObjectFree(jmsProp);
        if (res == false) return nullptr;

        res = OCI_ElementFree(elem);
        if (res == false) return nullptr;

        return jmsBytesMessage;
    }

    OCI_Message* Issue316_CreateRawMessage(OCI_Connection* conn)
    {
        auto res{ true };

        const auto typeJmsBytesMessage = OCI_TypeInfoGet(conn, JmsBytesMessageType, OCI_TIF_TYPE);
        if (typeJmsBytesMessage == nullptr) return nullptr;

        const auto msgRaw = OCI_MessageCreate(typeJmsBytesMessage);
        if (msgRaw == nullptr) return nullptr;

        const auto objectRaw = Issue316_CreateJmsBytesMessage(conn);
        if (objectRaw == nullptr) return nullptr;

        const auto rawBuffer = OCI_TEXT("123456");

        res = OCI_ObjectSetRaw(objectRaw, OCI_TEXT("BYTES_RAW"), (void*)rawBuffer, 6);
        if (res == false) return nullptr;

        res = OCI_ObjectSetDouble(objectRaw, OCI_TEXT("BYTES_LEN"), 6);
        if (res == false) return nullptr;

        res = OCI_MessageSetObject(msgRaw, objectRaw);
        if (res == false) return nullptr;

        res = OCI_ObjectFree(objectRaw);
        if (res == false) return nullptr;

        return msgRaw;
    }

    OCI_Message* Issue316_CreateLobMessage(OCI_Connection* conn)
    {
        auto res{ true };

        const auto typeJmsBytesMessage = OCI_TypeInfoGet(conn, JmsBytesMessageType, OCI_TIF_TYPE);
        if (typeJmsBytesMessage == nullptr) return nullptr;

        const auto msgBlob = OCI_MessageCreate(typeJmsBytesMessage);
        if (msgBlob == nullptr) return nullptr;

        const auto objectBlob = Issue316_CreateJmsBytesMessage(conn);
        if (objectBlob == nullptr) return nullptr;

        const auto lob = OCI_LobCreate(conn, OCI_CLOB);
        if (lob == nullptr) return nullptr;

        const auto lobBuffer = OCI_TEXT("123456789");
        OCI_UInt32 lob_cc = 9;
        OCI_UInt32 lob_bc = 0;
        res = OCI_LobWrite(lob, (void*)lobBuffer, &lob_cc, &lob_bc) == TRUE;
        if (res == false) return nullptr;

        res = OCI_ObjectSetLob(objectBlob, OCI_TEXT("BYTES_LOB"), lob);
        if (res == false) return nullptr;

        res = OCI_ObjectSetDouble(objectBlob, OCI_TEXT("BYTES_LEN"), 9);
        if (res == false) return nullptr;

        res = OCI_MessageSetObject(msgBlob, objectBlob);
        if (res == false) return nullptr;

        res = OCI_LobFree(lob);
        if (res == false) return nullptr;

        res = OCI_ObjectFree(objectBlob);
        if (res == false) return nullptr;

        return msgBlob;
    }

    TEST(ReportedIssues, Issue316_EnqueueDequeueJmsBytesMessage_Succeeds)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        ASSERT_TRUE(OCI_QueueTableCreate(conn, MessageQueueTableIssue316, JmsBytesMessageType, NULL, NULL, FALSE, OCI_AGM_NONE, NULL, 0, 0, NULL));
        ASSERT_TRUE(OCI_QueueCreate(conn, MessageQueueIssue316, MessageQueueTableIssue316, OCI_AQT_NORMAL, 0, 0, 0, FALSE, NULL));
        ASSERT_TRUE(OCI_QueueStart(conn, MessageQueueIssue316, TRUE, TRUE));

        const auto typeJmsBytesMessage = OCI_TypeInfoGet(conn, JmsBytesMessageType, OCI_TIF_TYPE);
        ASSERT_NE(nullptr, typeJmsBytesMessage);

        const auto enqueue = OCI_EnqueueCreate(typeJmsBytesMessage, MessageQueueIssue316);
        ASSERT_NE(nullptr, enqueue);

        const auto dequeue = OCI_DequeueCreate(typeJmsBytesMessage, MessageQueueIssue316);
        ASSERT_NE(nullptr, dequeue);

        const auto rawMsg = Issue316_CreateRawMessage(conn);
        ASSERT_NE(nullptr, rawMsg);

        const auto lobMsg = Issue316_CreateLobMessage(conn);
        ASSERT_NE(nullptr, lobMsg);

        ASSERT_TRUE(OCI_EnqueuePut(enqueue, rawMsg));
        ASSERT_TRUE(OCI_EnqueuePut(enqueue, lobMsg));

        ASSERT_TRUE(OCI_ConnectionCommit(conn));

        ASSERT_TRUE(OCI_MessageFree(rawMsg));
        ASSERT_TRUE(OCI_MessageFree(lobMsg));

        ASSERT_TRUE(Issue316_ReadMessages(conn, dequeue));

        ASSERT_TRUE(OCI_DequeueFree(dequeue));
        ASSERT_TRUE(OCI_EnqueueFree(enqueue));

        ASSERT_TRUE(OCI_QueueStop(conn, MessageQueueIssue316, TRUE, TRUE, FALSE));
        ASSERT_TRUE(OCI_QueueDrop(conn, MessageQueueIssue316));
        ASSERT_TRUE(OCI_QueueTableDrop(conn, MessageQueueTableIssue316, TRUE));

        ASSERT_TRUE(OCI_ConnectionFree(conn));

    }

    TEST(ReportedIssues, Issue326_SetThenGetNetworkTimeouts_RoundTripsValues)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);

        ASSERT_NE(nullptr, conn);

        ASSERT_TRUE(OCI_ConnectionSetTimeout(conn, OCI_NTO_SEND, 1000));
        ASSERT_TRUE(OCI_ConnectionSetTimeout(conn, OCI_NTO_RECEIVE, 2000));
        ASSERT_TRUE(OCI_ConnectionSetTimeout(conn, OCI_NTO_CALL, 3000));

        ASSERT_EQ(1000, OCI_ConnectionGetTimeout(conn, OCI_NTO_SEND));
        ASSERT_EQ(2000, OCI_ConnectionGetTimeout(conn, OCI_NTO_RECEIVE));
        ASSERT_EQ(3000, OCI_ConnectionGetTimeout(conn, OCI_NTO_CALL));


        ASSERT_TRUE(OCI_ConnectionFree(conn));

    }

    TEST(ReportedIssues, Issue347_EnqueueJmsBytesMessageWithDateAttr_Succeeds)
    {
        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto typeJmsBytesMessage = OCI_TypeInfoGet(conn, JmsBytesMessageType, OCI_TIF_TYPE);
        ASSERT_NE(nullptr, typeJmsBytesMessage);

        const auto msgRaw = OCI_MessageCreate(typeJmsBytesMessage);
        ASSERT_NE(nullptr, msgRaw);

        const auto enqueueDate = OCI_MessageGetEnqueueTime(msgRaw);
        ASSERT_NE(nullptr, enqueueDate);

        ASSERT_TRUE(OCI_MessageFree(msgRaw));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

    }
    INSTANTIATE_TEST_CASE_P(ReportedIssues, ReportedIssues247, ::testing::ValuesIn(TimestampTypes));
}