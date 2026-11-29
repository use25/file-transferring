#include "TCPConnectingClient.h"

#include <stdio.h>
#include <unistd.h>
#include <cstring>
#include <cassert>

#include "FileTransferServiceHelper.h"
#include "Protocol.h"
#include "IterationReturnCode.h"

TCPConnectingClient::TCPConnectingClient(const TCPServer& i_server, const int i_clientSocketFd, const sockaddr_in i_clientAddress)
    : m_server((TCPServer&)i_server)
    , m_socketFd(i_clientSocketFd)
    , m_socketAddress(i_clientAddress)
    , m_status(ClientStatus::IDLE)
{
}

TCPConnectingClient::~TCPConnectingClient()
{
    Cleanup();
}

void TCPConnectingClient::Reuse(int i_clientSocketFd, sockaddr_in i_clientAddress)
{
    assert(m_status == ClientStatus::POOLED);
    // Clean up old threads if still running somehow
    if (m_thread.joinable())
    {
        m_thread.join();
    }
    m_socketFd = i_clientSocketFd;
    m_socketAddress = i_clientAddress;
    m_status = ClientStatus::IDLE;
}

void TCPConnectingClient::Pool()
{
    Cleanup();
    m_socketFd = -1;
    m_status = ClientStatus::POOLED;
}

void TCPConnectingClient::StartThread()
{
    m_thread = std::thread(&TCPConnectingClient::MainThread, this);
}

void TCPConnectingClient::MainThread()
{
    memset(m_buffer, 0, myTCPConfig::BUFFER_SIZE);
    while (true)
    {
        IterationReturnCode result = MainThreadIteration();
        if (result == IterationReturnCode::BREAK)
        {
            break;
        }
    }

    close(m_socketFd);
    m_status = ClientStatus::DISCONNECTED;

    char client_ip[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &m_socketAddress.sin_addr, client_ip, sizeof(client_ip));
    printf("[server] client disconnected: %s:%d\n", client_ip, ntohs(m_socketAddress.sin_port));
}

IterationReturnCode TCPConnectingClient::MainThreadIteration()
{
    size_t lenFromClient;
    TCPHelper::ReturnCode result;

    m_status = ClientStatus::READ_ONGOING;
    result = TCPHelper::ReadN(m_socketFd, myTCPConfig::BUFFER_SIZE, m_buffer, lenFromClient);
    if (IterationReturnCode i = HandleSocketResult(result); i != IterationReturnCode::NONE)
    {
        return i;
    }
    printf("[server] Received from client: %.*s\n", (int)lenFromClient,  m_buffer);

    std::ifstream fileP;
    {
        std::string clientFileName(m_buffer, lenFromClient);
        if (!FileTransferServiceHelper::LookupAndOpenInFile(std::string_view(clientFileName), fileP))
        {
            // Don't call Cleanup here as fileP is failed
            return SendForbiddenProtocol();
        }
    }

    Protocol protocolToSend(true, 0);
    if (!FileTransferServiceHelper::GetFileSize(fileP, protocolToSend.m_fileSize))
    {
        CleanupForNextIteration(fileP, lenFromClient);
        return SendForbiddenProtocol();
    }

    result = TCPHelper::WriteN(m_socketFd, (const void*)&protocolToSend, sizeof(protocolToSend));
    if (IterationReturnCode i = HandleSocketResult(result); i != IterationReturnCode::NONE)
    {
        CleanupForNextIteration(fileP, lenFromClient);
        return i;
    }

    // Handle files with exactly 0 bytes
    if (protocolToSend.m_fileSize == 0)
    {
        CleanupForNextIteration(fileP, lenFromClient);
        return IterationReturnCode::CONTINUE;
    }

    if (IterationReturnCode i = WriteFileToClient(fileP, protocolToSend.m_fileSize); i != IterationReturnCode::NONE)
    {
        return i;
    }

    CleanupForNextIteration(fileP, lenFromClient);
    return IterationReturnCode::NONE;
}

IterationReturnCode TCPConnectingClient::HandleSocketResult(const TCPHelper::ReturnCode i_code)
{
    if (i_code == TCPHelper::ReturnCode::ERROR_SOCKET_CLOSED)
    {
        return IterationReturnCode::BREAK;
    }

    if (i_code < TCPHelper::ReturnCode::SUCCESS)
    {
        // TODO: Decide how to handle logic errors without having to disconnect
        return IterationReturnCode::BREAK;
    }
    return IterationReturnCode::NONE;
}

IterationReturnCode TCPConnectingClient::SendForbiddenProtocol()
{
    Protocol protocolToSend(false, 0);
    TCPHelper::ReturnCode result = TCPHelper::WriteN(m_socketFd, (const void*)&protocolToSend, sizeof(protocolToSend));
    // Continue or end loop no matter what
    return HandleSocketResult(result);
}

void TCPConnectingClient::CleanupForNextIteration(std::ifstream& i_fileP, const size_t i_lenFromClient)
{
    i_fileP.close();
    memset(m_buffer, 0, i_lenFromClient);
}

IterationReturnCode TCPConnectingClient::WriteFileToClient(std::ifstream& i_fileP, uint64_t& i_fileSize)
{
    while (i_fileSize > myTCPConfig::BUFFER_SIZE)
    {
        i_fileSize -= myTCPConfig::BUFFER_SIZE;
        i_fileP.read(m_buffer, myTCPConfig::BUFFER_SIZE);
        TCPHelper::ReturnCode result = TCPHelper::WriteExact(m_socketFd, &m_buffer, myTCPConfig::BUFFER_SIZE);
        if (IterationReturnCode i = HandleSocketResult(result); i != IterationReturnCode::NONE)
        {
            return i;
        }
    }

    i_fileP.read(m_buffer, i_fileSize);
    TCPHelper::ReturnCode result = TCPHelper::WriteExact(m_socketFd, &m_buffer, i_fileSize);
    return HandleSocketResult(result);
}

ClientStatus TCPConnectingClient::GetStatus()
{
    return m_status;
}

void TCPConnectingClient::Cleanup()
{
    if (m_thread.joinable())
    {
        m_thread.join();
    }
}