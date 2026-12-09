#include <iostream>

#include "ocilib.hpp"

using namespace ocilib;

int main()
{
    try
    {
        Environment env;

        AuthInfo auth(env);
        auth.SetCredentials("sys_usr", "sys_pwd");
        auth.SetSessionMode(Environment::SessionSysDba | Environment::SessionPreAuth);

        /* start remote instance */
        env.StartDatabase(auth, "db", Environment::StartForce, Environment::StartFull);

        /* shutdown remote instance */
        env.ShutdownDatabase(auth, "db", Environment::ShutdownAbort, Environment::ShutdownFull);
    }
    catch (const std::exception &ex)
    {
        std::cout << ex.what() << std::endl;
    }
    return EXIT_SUCCESS;
}
