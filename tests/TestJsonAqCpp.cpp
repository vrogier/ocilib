#include "ocilib_tests.h"
#include "TestFeatures.h"

using namespace ocilib;

namespace TestCppApi
{
    static const OCI_Char* JsonAqQueueTable = OCI_TEXT("TestJsonAqCppTable");
    static const OCI_Char* JsonAqQueueName  = OCI_TEXT("TestJsonAqCppQueue");

    static void DropJsonAqArtifacts(const Connection& con)
    {
        try
        {
            Queue::Stop(con, JsonAqQueueName, true, true, false);
            Queue::Drop(con, JsonAqQueueName);
            QueueTable::Drop(con, JsonAqQueueTable, true);
        }
        catch (...)
        {
        }
    }

    static void CreateJsonAqArtifacts(const Connection& con)
    {
        QueueTable::Create(con, JsonAqQueueTable, OCI_TEXT("JSON"), false);
        Queue::Create(con, JsonAqQueueName, JsonAqQueueTable);
        Queue::Start(con, JsonAqQueueName);
    }

    TEST(TestJsonAq, EnqueueThenDequeueJsonMessage_RoundTripsPayload)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);

        // Arrange
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        DropJsonAqArtifacts(con);
        CreateJsonAqArtifacts(con);

        auto jsonType = TypeInfo(con, OCI_TEXT("SYS.JSON"), TypeInfo::TypeInfoType(TypeInfo::Type));

        auto msg = Message(jsonType);
        auto json = Json(con);
        json.FromString(OCI_TEXT("{\"kind\":\"aq\",\"n\":42}"));
        msg.SetPayload<Json>(json);

        auto enq = Enqueue(jsonType, JsonAqQueueName);
        enq.SetVisibility(Enqueue::EnqueueVisibility(Enqueue::Immediate));

        auto deq = Dequeue(jsonType, JsonAqQueueName);
        deq.SetMode(Dequeue::DequeueMode(Dequeue::Remove));
        deq.SetVisibility(Dequeue::DequeueVisibility(Dequeue::Immediate));
        deq.SetNavigation(Dequeue::NavigationMode(Dequeue::FirstMessage));
        deq.SetWaitTime(5);

        // Act
        enq.Put(msg);
        auto out = deq.Get();

        // Assert
        ASSERT_TRUE(out);
        const auto text = out.GetPayload<Json>().ToString();
        EXPECT_NE(String::npos, text.find(OCI_TEXT("aq")));
        EXPECT_NE(String::npos, text.find(OCI_TEXT("42")));

        DropJsonAqArtifacts(con);
    }

    TEST(TestJsonAq, SetJsonPayloadThenDestroySource_MessageRetainsDocumentCopy)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);

        // Arrange
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        auto jsonType = TypeInfo(con, OCI_TEXT("SYS.JSON"), TypeInfo::TypeInfoType(TypeInfo::Type));
        auto msg = Message(jsonType);

        // Act
        {
            auto json = Json(con);
            json.FromString(OCI_TEXT("{\"copy\":\"original\"}"));
            msg.SetPayload<Json>(json);
        }

        // Assert
        const auto text = msg.GetPayload<Json>().ToString();
        EXPECT_NE(String::npos, text.find(OCI_TEXT("original")));
    }

    TEST(TestJsonAq, DequeueTwoMessagesSequentially_SecondPayloadIsNotStale)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);

        // Arrange
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        DropJsonAqArtifacts(con);
        CreateJsonAqArtifacts(con);

        auto jsonType = TypeInfo(con, OCI_TEXT("SYS.JSON"), TypeInfo::TypeInfoType(TypeInfo::Type));

        auto enq = Enqueue(jsonType, JsonAqQueueName);
        enq.SetVisibility(Enqueue::EnqueueVisibility(Enqueue::Immediate));

        for (const auto* seq : { OCI_TEXT("one"), OCI_TEXT("two") })
        {
            auto msg = Message(jsonType);
            auto json = Json(con);
            json.FromString(String(OCI_TEXT("{\"seq\":\"")) + seq + OCI_TEXT("\"}"));
            msg.SetPayload<Json>(json);
            enq.Put(msg);
        }

        auto deq = Dequeue(jsonType, JsonAqQueueName);
        deq.SetMode(Dequeue::DequeueMode(Dequeue::Remove));
        deq.SetVisibility(Dequeue::DequeueVisibility(Dequeue::Immediate));
        deq.SetNavigation(Dequeue::NavigationMode(Dequeue::FirstMessage));
        deq.SetWaitTime(5);

        // Act
        auto first = deq.Get();
        ASSERT_TRUE(first);
        const auto firstText = first.GetPayload<Json>().ToString();
        auto second = deq.Get();

        // Assert
        ASSERT_TRUE(second);
        const auto secondText = second.GetPayload<Json>().ToString();
        EXPECT_NE(String::npos, firstText.find(OCI_TEXT("one")));
        EXPECT_NE(String::npos, secondText.find(OCI_TEXT("two")));
        EXPECT_EQ(String::npos, secondText.find(OCI_TEXT("one")));

        DropJsonAqArtifacts(con);
    }

    TEST(TestJsonAq, EnqueuePutWithUnsetJsonPayload_ThrowsInvalidCombination)
    {
        SKIP_IF_FEATURE_UNSUPPORTED(OCI_FEATURE_JSON);

        // Arrange
        Environment& env = GetEnvironmentCpp();
        auto con = Connection(AuthInfo(env, USR, PWD), DBS);
        DropJsonAqArtifacts(con);
        CreateJsonAqArtifacts(con);

        auto jsonType = TypeInfo(con, OCI_TEXT("SYS.JSON"), TypeInfo::TypeInfoType(TypeInfo::Type));
        auto msg = Message(jsonType);
        auto enq = Enqueue(jsonType, JsonAqQueueName);

        // Act / Assert
        try
        {
            enq.Put(msg);
            FAIL() << "expected ocilib::Exception";
        }
        catch (const ocilib::Exception& e)
        {
            EXPECT_EQ(OCI_ERR_INVALID_COMBINATION, e.GetCode());
        }

        DropJsonAqArtifacts(con);
    }
}
