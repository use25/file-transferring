#include "TCPClient.h"

#include <stdio.h>
#include <cstring>
#include <unistd.h>

#include <filesystem>
#include <fstream>
#include <iostream>

#include "myTCPConfig.h"
#include "IterationReturnCode.h"
#include "Protocol.h"
#include "TCPHelper.h"
#include "FileTransferServiceHelper.h"

TCPClient::TCPClient()
    : m_socketFd(socket(myTCPConfig::ADDR_FAMILY, SOCK_STREAM, IPPROTO_TCP))
{
    if (m_socketFd < 0)
    {
        perror("socket() failed");
        return;
    }

    if (myTCPConfig::OPT_REUSES_ADDRESS)
    {
        int opt = 1;
        setsockopt(m_socketFd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    }

    memset(&m_socketAddress, 0, sizeof(m_socketAddress));
    m_socketAddress.sin_family = myTCPConfig::ADDR_FAMILY;
    m_socketAddress.sin_port = htons(myTCPConfig::SERVER_PORT);
    if (inet_pton(AF_INET, myTCPConfig::SERVER_IP, &m_socketAddress.sin_addr) <= 0)
    {
        // This should have never happened unless SERVER_IP is mistyped
        printf("[client] inet_pton failed - invalid address. Will connect to localhost by default.\n");
        memset(&m_socketAddress.sin_addr, 0, sizeof(m_socketAddress.sin_addr));
    }
}

TCPClient::~TCPClient()
{
    if (m_socketFd >= 0)
    {
        close(m_socketFd);
    }
}

bool TCPClient::Connect()
{
    if (m_socketFd < 0)
    {
        printf("[client] Connect failed. m_socketFd value is negative.\n");
        return false;
    }

    // TCP three-way handshake (SYN, SYN-ACK, ACK). It blocks until the connection is established or fails.
    if (connect(m_socketFd, (sockaddr*)&m_socketAddress, sizeof(m_socketAddress)) < 0)
    {
        perror("connect() failed - is the server running?");
        return false;
    }

    printf("[client] Start listening\n");

    while (true)
    {
        IterationReturnCode result = MainThreadIteration();
        if (result == IterationReturnCode::BREAK)
        {
            break;
        }
    }
    return false;
}

IterationReturnCode TCPClient::MainThreadIteration()
{
    // Send/receive loop.
    char buffer[myTCPConfig::BUFFER_SIZE];
    memset(buffer, 0, myTCPConfig::BUFFER_SIZE);
    std::string filePath;
    TCPHelper::ReturnCode result;

    if (IterationReturnCode r = ProcessInput(filePath); r != IterationReturnCode::NONE)
    {
        return r;
    }

    result = TCPHelper::WriteN(m_socketFd, filePath.data(), filePath.length());
    if (result < TCPHelper::ReturnCode::SUCCESS)
    {
        printf("[client] write to server failed.\n");
        return IterationReturnCode::BREAK;
    }

    Protocol receivedProtocol(false, 0);
    if (IterationReturnCode r = ProcessProtocol(receivedProtocol); r != IterationReturnCode::NONE)
    {
        return r;
    }

    // TODO: No append mode. Need to implement confirm to overwrite existing file and write to different file path
    std::ofstream fp;
    if (!FileTransferServiceHelper::CreateDirAndOpenOutFile(filePath.data(), fp))
    {
        return IterationReturnCode::BREAK;
    }

    if (receivedProtocol.m_fileSize == 0)
    {
        fp.close();
        // Clean up before next read session
        printf("[client] wrote successfully\n");
        return IterationReturnCode::CONTINUE;
    }

    if (IterationReturnCode r = ReadFileFromServerAndSave(fp, receivedProtocol.m_fileSize); r != IterationReturnCode::NONE)
    {
        return r;
    }

    printf("[client] wrote successfully\n");
    return IterationReturnCode::NONE;
}

IterationReturnCode TCPClient::ProcessInput(std::string& o_fileName)
{
    printf("> ");
    if (!std::getline(std::cin, o_fileName))
    {
        // Intended quit, so this returns true
        return IterationReturnCode::BREAK; // e.g. Ctrl+D
    }

    if (o_fileName.empty())
    {
        return IterationReturnCode::CONTINUE;
    }

    // Intended quit, so this returns true
    if (o_fileName == "quit")
    {
        return IterationReturnCode::BREAK;
    }
    
    return IterationReturnCode::NONE;
}

IterationReturnCode TCPClient::ProcessProtocol(Protocol& o_protocol)
{
    size_t len_from_server;
    TCPHelper::ReturnCode result = TCPHelper::ReadN(m_socketFd, sizeof(Protocol), &o_protocol, len_from_server);
    if (result < TCPHelper::ReturnCode::SUCCESS)
    {
        printf("[client] read protocol failed.\n");
        return IterationReturnCode::BREAK;
    }
    
    if (!o_protocol.m_isApproved)
    {
        printf("[client] Forbidden.\n");
        return IterationReturnCode::CONTINUE;
    }
    return IterationReturnCode::NONE;
}

IterationReturnCode TCPClient::ReadFileFromServerAndSave(std::ofstream& i_fileP, size_t& i_fileSize)
{
    char buffer[myTCPConfig::BUFFER_SIZE];
    while (i_fileSize > myTCPConfig::BUFFER_SIZE)
    {
        i_fileSize -= myTCPConfig::BUFFER_SIZE;
        TCPHelper::ReturnCode result = TCPHelper::ReadExact(m_socketFd, myTCPConfig::BUFFER_SIZE, &buffer);
        if (result < TCPHelper::ReturnCode::SUCCESS)
        {
            if (result == TCPHelper::ReturnCode::ERROR_SOCKET_CLOSED)
            {
                return IterationReturnCode::BREAK;
            }
            // TODO: Decide how to handle logic errors without having to disconnect
            return IterationReturnCode::BREAK;
        }
        i_fileP.write(buffer, myTCPConfig::BUFFER_SIZE);
    }

    TCPHelper::ReturnCode result = TCPHelper::ReadExact(m_socketFd, i_fileSize, &buffer);
    if (result < TCPHelper::ReturnCode::SUCCESS)
    {
        if (result == TCPHelper::ReturnCode::ERROR_SOCKET_CLOSED)
        {
            return IterationReturnCode::BREAK;
        }
        // TODO: Decide how to handle logic errors without having to disconnect
        return IterationReturnCode::BREAK;
    }
    i_fileP.write(buffer, i_fileSize);
    return IterationReturnCode::NONE;
}