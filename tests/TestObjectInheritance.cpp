#include "ocilib_tests.h"

namespace TestCApi
{
    TEST(TestObjectInheritance, OCI_TypeInfoGetSuperType)
    {
        ExecDML(OCI_TEXT("create type TestObjectInheritanceVehicule as object (code  number, name  varchar2(30)) not final"));
        ExecDML(OCI_TEXT("create type TestObjectInheritanceCar under TestObjectInheritanceVehicule (price  number) not final"));
        ExecDML(OCI_TEXT("create type TestObjectInheritanceRacingCar under TestObjectInheritanceCar (speed  number)"));

        auto env = GetEnvironment(nullptr);

        ASSERT_NE(nullptr, env);

        const auto conn = OCI_ConnectionCreate(env, DBS, USR, PWD, OCI_SESSION_DEFAULT);
        ASSERT_NE(nullptr, conn);

        const auto stmt = OCI_StatementCreate(conn);
        ASSERT_NE(nullptr, stmt);

        OCI_Char buffer[512];
        OCI_UInt32 size = sizeof(buffer) - 1;

        const auto racingCar = OCI_ObjectCreate(OCI_TypeInfoGet(conn, OCI_TEXT("TestObjectInheritanceRacingCar"), OCI_TIF_TYPE));
        ASSERT_NE(nullptr, racingCar);

        ASSERT_TRUE(OCI_StatementPrepare(stmt, OCI_TEXT("begin :obj := TestObjectInheritanceRacingCar(1,'Formula1', 123456789, 300); end;")));
        ASSERT_NE(nullptr, OCI_StatementBindObject(stmt, OCI_TEXT("obj"), racingCar, OCI_BDM_OUT));
        ASSERT_TRUE(OCI_StatementExecutePrepared(stmt));
        ASSERT_TRUE(OCI_ObjectToText(racingCar, &size, buffer));

        ASSERT_EQ(String(OCI_TEXT("TESTOBJECTINHERITANCERACINGCAR(1, 'Formula1', 123456789, 300)")), String(buffer));

        const auto typinfRacingCar = OCI_ObjectGetTypeInfo(racingCar);
        ASSERT_NE(nullptr, typinfRacingCar);
        const auto typinfCar = OCI_TypeInfoGetSuperType(typinfRacingCar);
        ASSERT_NE(nullptr, typinfCar);
        const auto typinfVehicule = OCI_TypeInfoGetSuperType(typinfCar);
        ASSERT_NE(nullptr, typinfVehicule);

        ASSERT_EQ(String(OCI_TEXT("TESTOBJECTINHERITANCERACINGCAR")), String(OCI_TypeInfoGetName(typinfRacingCar)));
        ASSERT_EQ(String(OCI_TEXT("TESTOBJECTINHERITANCECAR")), String(OCI_TypeInfoGetName(typinfCar)));
        ASSERT_EQ(String(OCI_TEXT("TESTOBJECTINHERITANCEVEHICULE")), String(OCI_TypeInfoGetName(typinfVehicule)));

        ASSERT_EQ(TRUE, OCI_TypeInfoIsFinalType(typinfRacingCar));
        ASSERT_EQ(FALSE, OCI_TypeInfoIsFinalType(typinfCar));
        ASSERT_EQ(FALSE, OCI_TypeInfoIsFinalType(typinfVehicule));

        ASSERT_TRUE(OCI_ObjectFree(racingCar));
        ASSERT_TRUE(OCI_StatementFree(stmt));
        ASSERT_TRUE(OCI_ConnectionFree(conn));

        ExecDML(OCI_TEXT("drop type TestObjectInheritanceRacingCar"));
        ExecDML(OCI_TEXT("drop type TestObjectInheritanceCar"));
        ExecDML(OCI_TEXT("drop type TestObjectInheritanceVehicule"));
    }
}