#include "ocilib_tests.h"
#include "TestFeatures.h"

#include <cstring>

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
    class TestJsonAqOps : public ::testing::Test
    {
    protected:
        OCI_Connection* conn = nullptr;
        OCI_TypeInfo* inf = nullptr;

        void SetUp() override
        {
            if (!FeatureAvailableCaps(OCI_FEATURE_JSON)) return;

            conn = OCI_ConnectionCreate(GetAuthInfo(), DBS);
            ASSERT_NE(nullptr, conn);

            OCI_QueueStop(conn, OCI_TEXT("TestJsonAqQueue"), TRUE, TRUE, FALSE);
            OCI_QueueDrop(conn, OCI_TEXT("TestJsonAqQueue"));
            OCI_QueueTableDrop(conn, OCI_TEXT("TestJsonAqTable"), TRUE);

            ASSERT_TRUE(OCI_QueueTableCreate(conn, OCI_TEXT("TestJsonAqTable"), OCI_TEXT("JSON"),
                                             NULL, NULL, FALSE, OCI_AGM_NONE, NULL, 0, 0, NULL));
            ASSERT_TRUE(OCI_QueueCreate(conn, OCI_TEXT("TestJsonAqQueue"), OCI_TEXT("TestJsonAqTable"), OCI_AQT_NORMAL, 0, 0, 0, FALSE, NULL));
            ASSERT_TRUE(OCI_QueueStart(conn, OCI_TEXT("TestJsonAqQueue"), TRUE, TRUE));

            inf = OCI_TypeInfoGet(conn, OCI_TEXT("SYS.JSON"), OCI_TIF_TYPE);
            ASSERT_NE(nullptr, inf);
        }

        void TearDown() override
        {
            if (inf) OCI_TypeInfoFree(inf);
            if (conn)
            {
                OCI_QueueStop(conn, OCI_TEXT("TestJsonAqQueue"), TRUE, TRUE, FALSE);
                OCI_QueueDrop(conn, OCI_TEXT("TestJsonAqQueue"));
                OCI_QueueTableDrop(conn, OCI_TEXT("TestJsonAqTable"), TRUE);
                OCI_ConnectionFree(conn);
            }
        }

        OCI_Enqueue* CreateImmediateEnqueue()
        {
            const auto enq = OCI_EnqueueCreate(inf, OCI_TEXT("TestJsonAqQueue"));
            if (enq)
            {
                OCI_EnqueueSetVisibility(enq, OCI_AMV_IMMEDIATE);
            }
            return enq;
        }

        OCI_Dequeue* CreateImmediateDequeue()
        {
            const auto deq = OCI_DequeueCreate(inf, OCI_TEXT("TestJsonAqQueue"));
            if (deq)
            {
                OCI_DequeueSetMode(deq, OCI_ADM_REMOVE);
                OCI_DequeueSetVisibility(deq, OCI_AMV_IMMEDIATE);
                OCI_DequeueSetNavigation(deq, OCI_ADN_FIRST_MSG);
                OCI_DequeueSetWaitTime(deq, 5);
            }
            return deq;
        }

        void EnqueueJsonDocument(const OCI_Char* text)
        {
            const auto enq = CreateImmediateEnqueue();
            EXPECT_NE(nullptr, enq);
            const auto msg = OCI_MessageCreate(inf);
            EXPECT_NE(nullptr, msg);
            const auto json = JsonFromText(conn, text);
            EXPECT_NE(nullptr, json);

            EXPECT_TRUE(OCI_MessageSetJson(msg, json));
            EXPECT_TRUE(OCI_EnqueuePut(enq, msg));

            OCI_JsonFree(json);
            OCI_MessageFree(msg);
            OCI_EnqueueFree(enq);
        }
    };

    TEST_F(TestJsonAqOps, EnqueueThenDequeueJsonMessage_RoundTripsPayload)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);

        // Arrange
        const auto enq = CreateImmediateEnqueue();
        ASSERT_NE(nullptr, enq);
        const auto deq = CreateImmediateDequeue();
        ASSERT_NE(nullptr, deq);
        const auto msg = OCI_MessageCreate(inf);
        ASSERT_NE(nullptr, msg);
        const auto json = JsonFromText(conn, OCI_TEXT("{\"kind\":\"aq\",\"n\":42}"));
        ASSERT_NE(nullptr, json);
        ASSERT_TRUE(OCI_MessageSetJson(msg, json));

        // Act
        ASSERT_TRUE(OCI_EnqueuePut(enq, msg));
        const auto out = OCI_DequeueGet(deq);

        // Assert
        ASSERT_NE(nullptr, out);
        const auto outJson = OCI_MessageGetJson(out);
        ASSERT_NE(nullptr, outJson);
        const String text = GetJsonText(outJson);
        EXPECT_NE(String::npos, text.find(OCI_TEXT("aq")));
        EXPECT_NE(String::npos, text.find(OCI_TEXT("42")));

        ASSERT_TRUE(OCI_JsonFree(json));
        ASSERT_TRUE(OCI_MessageFree(msg));
        ASSERT_TRUE(OCI_DequeueFree(deq));
        ASSERT_TRUE(OCI_EnqueueFree(enq));
    }

    TEST_F(TestJsonAqOps, SetJsonThenFreeSource_MessageRetainsDocumentCopy)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);

        // Arrange
        const auto msg = OCI_MessageCreate(inf);
        ASSERT_NE(nullptr, msg);
        const auto json = JsonFromText(conn, OCI_TEXT("{\"copy\":\"original\"}"));
        ASSERT_NE(nullptr, json);
        ASSERT_TRUE(OCI_MessageSetJson(msg, json));

        // Act
        ASSERT_TRUE(OCI_JsonFree(json));

        // Assert
        const auto msgJson = OCI_MessageGetJson(msg);
        ASSERT_NE(nullptr, msgJson);
        const String text = GetJsonText(msgJson);
        EXPECT_NE(String::npos, text.find(OCI_TEXT("original")));

        ASSERT_TRUE(OCI_MessageFree(msg));
    }

    TEST_F(TestJsonAqOps, DequeueTwoMessagesSequentially_SecondPayloadIsNotStale)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);

        // Arrange
        EnqueueJsonDocument(OCI_TEXT("{\"seq\":\"one\"}"));
        EnqueueJsonDocument(OCI_TEXT("{\"seq\":\"two\"}"));
        const auto deq = CreateImmediateDequeue();
        ASSERT_NE(nullptr, deq);

        // Act
        const auto first = OCI_DequeueGet(deq);
        ASSERT_NE(nullptr, first);
        const String firstText = GetJsonText(OCI_MessageGetJson(first));
        const auto second = OCI_DequeueGet(deq);

        // Assert
        ASSERT_NE(nullptr, second);
        const auto secondJson = OCI_MessageGetJson(second);
        ASSERT_NE(nullptr, secondJson);
        const String secondText = GetJsonText(secondJson);
        EXPECT_NE(String::npos, firstText.find(OCI_TEXT("one")));
        EXPECT_NE(String::npos, secondText.find(OCI_TEXT("two")));
        EXPECT_EQ(String::npos, secondText.find(OCI_TEXT("one")));

        ASSERT_TRUE(OCI_DequeueFree(deq));
    }

    TEST_F(TestJsonAqOps, EnqueuePutWithUnsetJsonPayload_ReturnsFalse)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);

        // Arrange
        const auto enq = CreateImmediateEnqueue();
        ASSERT_NE(nullptr, enq);
        const auto msg = OCI_MessageCreate(inf);
        ASSERT_NE(nullptr, msg);

        // Act
        const auto result = OCI_EnqueuePut(enq, msg);

        // Assert
        EXPECT_FALSE(result);
        const auto err = OCI_GetLastError();
        ASSERT_NE(nullptr, err);
        EXPECT_EQ(OCI_ERR_INVALID_COMBINATION, OCI_ErrorGetCode(err));

        ASSERT_TRUE(OCI_MessageFree(msg));
        ASSERT_TRUE(OCI_EnqueueFree(enq));
    }

    TEST_F(TestJsonAqOps, MessageResetAfterSetJson_ClearsPayload)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);

        // Arrange
        const auto msg = OCI_MessageCreate(inf);
        ASSERT_NE(nullptr, msg);
        const auto json = JsonFromText(conn, OCI_TEXT("{\"reset\":true}"));
        ASSERT_NE(nullptr, json);
        ASSERT_TRUE(OCI_MessageSetJson(msg, json));

        // Act
        ASSERT_TRUE(OCI_MessageReset(msg));

        // Assert
        EXPECT_EQ(nullptr, OCI_MessageGetJson(msg));

        ASSERT_TRUE(OCI_JsonFree(json));
        ASSERT_TRUE(OCI_MessageFree(msg));
    }

    TEST_F(TestJsonAqOps, SetJsonNullClearsPayload)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);

        // Arrange
        const auto msg = OCI_MessageCreate(inf);
        ASSERT_NE(nullptr, msg);
        const auto json = JsonFromText(conn, OCI_TEXT("{\"clear\":true}"));
        ASSERT_NE(nullptr, json);
        ASSERT_TRUE(OCI_MessageSetJson(msg, json));

        // Act
        ASSERT_TRUE(OCI_MessageSetJson(msg, nullptr));

        // Assert
        EXPECT_EQ(nullptr, OCI_MessageGetJson(msg));

        ASSERT_TRUE(OCI_JsonFree(json));
        ASSERT_TRUE(OCI_MessageFree(msg));
    }

    TEST_F(TestJsonAqOps, SetJsonOnRawMessage_ReturnsFalse)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);

        // Arrange
        const auto rawInf = OCI_TypeInfoGet(conn, OCI_TEXT("SYS.RAW"), OCI_TIF_TYPE);
        ASSERT_NE(nullptr, rawInf);
        const auto msg = OCI_MessageCreate(rawInf);
        ASSERT_NE(nullptr, msg);

        // Act
        const auto result = OCI_MessageSetJson(msg, nullptr);

        // Assert
        EXPECT_FALSE(result);

        ASSERT_TRUE(OCI_MessageFree(msg));
        ASSERT_TRUE(OCI_TypeInfoFree(rawInf));
    }

    TEST_F(TestJsonAqOps, GetJsonOnRawMessage_ReturnsNull)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);

        // Arrange
        const auto rawInf = OCI_TypeInfoGet(conn, OCI_TEXT("SYS.RAW"), OCI_TIF_TYPE);
        ASSERT_NE(nullptr, rawInf);
        const auto msg = OCI_MessageCreate(rawInf);
        ASSERT_NE(nullptr, msg);

        // Act
        const auto json = OCI_MessageGetJson(msg);

        // Assert
        EXPECT_EQ(nullptr, json);

        ASSERT_TRUE(OCI_MessageFree(msg));
        ASSERT_TRUE(OCI_TypeInfoFree(rawInf));
    }
}
