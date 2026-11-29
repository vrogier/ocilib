#include "ocilib_tests.h"

namespace TestCppApi
{
    using namespace ocilib;

    TEST(TestAgentCpp, AgentGettersAndSetters_RoundTripValues)
    {
        Environment& env = GetEnvironmentCpp();
        auto conn = Connection(AuthInfo(env, USR, PWD), DBS);

        auto agent = Agent(conn, OCI_TEXT("TestAgent_Name"), OCI_TEXT("TestAgent_Address"));
        ASSERT_EQ(String(OCI_TEXT("TestAgent_Name")), agent.GetName());
        ASSERT_EQ(String(OCI_TEXT("TestAgent_Address")), agent.GetAddress());

        agent.SetName(OCI_TEXT("TestAgent_NewName"));
        agent.SetAddress(OCI_TEXT("TestAgent_NewAddress"));

        ASSERT_EQ(String(OCI_TEXT("TestAgent_NewName")), agent.GetName());
        ASSERT_EQ(String(OCI_TEXT("TestAgent_NewAddress")), agent.GetAddress());
    }
}
