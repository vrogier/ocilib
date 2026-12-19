#include "ocilib_tests.h"
#include <cstring>

namespace TestCppApi
{
    using namespace ocilib;

    TEST(TestMessageCpp, SetThenGetRawPayloadAndProperties_RoundTripsValues)
    {
        Environment& env = GetEnvironmentCpp();
        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);

        auto rawType = TypeInfo(conn, OCI_TEXT("SYS.RAW"), TypeInfo::TypeInfoType(TypeInfo::Type));

        auto msg = Message(rawType);

        Raw payload{ 0x01, 0x02, 0x03, 0x04 };
        msg.SetPayload<Raw>(payload);
        ASSERT_EQ(payload, msg.GetPayload<Raw>());

        msg.SetPriority(7);
        ASSERT_EQ(7, msg.GetPriority());

        msg.SetEnqueueDelay(2);
        ASSERT_EQ(2, msg.GetEnqueueDelay());

        msg.SetExpiration(60);
        ASSERT_EQ(60, msg.GetExpiration());

        msg.SetCorrelation(OCI_TEXT("corr"));
        ASSERT_EQ(String(OCI_TEXT("corr")), msg.GetCorrelation());

        msg.SetExceptionQueue(OCI_TEXT("exception_queue"));
        ASSERT_EQ(String(OCI_TEXT("exception_queue")), msg.GetExceptionQueue());

        Raw originalID{ 0xAA, 0xBB };
        msg.SetOriginalID(originalID);
        ASSERT_EQ(originalID, msg.GetOriginalID());

        ASSERT_TRUE(msg.GetState() == Message::Ready);
        ASSERT_EQ(0, msg.GetAttemptCount());

        auto enqueueTime = msg.GetEnqueueTime();
        ASSERT_TRUE(enqueueTime);
        EXPECT_EQ(msg.GetHandle(), enqueueTime.GetParent());

        const auto clonedTime = enqueueTime.Clone();
        ASSERT_NE(nullptr, clonedTime.GetParent());
        EXPECT_EQ(ocilib::core::HandleKind::Environment, clonedTime.GetParent()->GetKind());

        (void)msg.GetID();
    }

    TEST(TestMessageCpp, ResetOnMessage_ClearsProperties)
    {
        Environment& env = GetEnvironmentCpp();
        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);

        auto rawType = TypeInfo(conn, OCI_TEXT("SYS.RAW"), TypeInfo::TypeInfoType(TypeInfo::Type));

        auto msg = Message(rawType);

        msg.SetPayload<Raw>(Raw{ 0x01, 0x02 });
        msg.SetPriority(5);
        msg.SetCorrelation(OCI_TEXT("to reset"));
        msg.SetOriginalID(Raw{ 0xCC });

        msg.Reset();

        ASSERT_EQ(0, msg.GetPriority());
        ASSERT_TRUE(msg.GetCorrelation().empty());
        ASSERT_TRUE(msg.GetPayload<Raw>().empty());
        ASSERT_TRUE(msg.GetOriginalID().empty());
    }
}
