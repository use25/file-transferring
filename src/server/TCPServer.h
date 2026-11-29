#pragma once
#include <arpa/inet.h>
#include <vector>
#include <mutex>
#include <memory>
#include <thread>

#include "myTCPConfig.h"

class TCPConnectingClient;

class TCPServer
{
public:
    TCPServer();
    ~TCPServer();

    bool StartListen(); // False if it fails to listen
    int GetSocketFd();

private:
    /* StartListen flows */
    void PoolDisconnectedClients();
    void SetupClient(const int i_socketFd, const sockaddr_in i_address);

private:
    sockaddr_in m_socketAddress;
    int m_socketFd;
    std::vector<std::unique_ptr<TCPConnectingClient>> m_connectingClients;
    std::vector<std::unique_ptr<TCPConnectingClient>> m_pooledClients;
    bool m_isBinded = false;
};