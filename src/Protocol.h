#pragma once

#include <cstdint>

// TODO: Proper padding and encoding this struct later
struct Protocol
{
    bool m_isApproved;
    uint8_t m_reserved[7] = {};
    uint64_t m_fileSize;

    Protocol(bool i_isApproved, uint64_t i_fileSize)
    : m_isApproved(i_isApproved), m_fileSize(i_fileSize)
    {
    }
};

static_assert(sizeof(Protocol) == 16);