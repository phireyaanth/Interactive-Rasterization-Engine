#include <cstdlib>

#include "app/App.h"


int main(int argc, char * argv[])
{
    printf("Starting up\n");
    fflush(stdout);
    try
    {
        fprintf(stderr, "START stderr\n");
        fflush(stderr);
        App & app {App::getInstance()};
        app.run();
    }
    catch (...)
    {
        throw;
    }

    return EXIT_SUCCESS;
}
