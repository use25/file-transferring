#include <csignal>
#include <cstdlib>
#include <stdio.h>

#include "client/TCPClient.h"

int main()
{
    setvbuf(stdout, nullptr, _IOLBF, 0);
    std::signal(SIGPIPE, SIG_IGN);

    TCPClient myClient = TCPClient();
    if (!myClient.Connect())
    {
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}