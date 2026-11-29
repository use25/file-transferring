#pragma once

#include <arpa/inet.h>
#include <string>

enum class IterationReturnCode : unsigned char;

struct Protocol;
class TCPConnectingServer;

class TCPClient
{
public:
    TCPClient();
    ~TCPClient();

    bool Connect(); // False if it fails to connect
    int GetSocketFd();

private:
    IterationReturnCode MainThreadIteration();
    IterationReturnCode ProcessInput(std::string& o_fileName);
    IterationReturnCode ProcessProtocol(Protocol& o_protocol);
    IterationReturnCode ReadFileFromServerAndSave(std::ofstream& i_fileP, size_t& i_fileSize);

private:
    sockaddr_in m_socketAddress;
    int m_socketFd;
};