#include "NetworkPC.h"

bool CNetworkPC::sm_network_up;

CNetworkPC::CNetworkPC()
{
}

CNetworkPC::~CNetworkPC()
{
}

void CNetworkPC::SetNetworkUp(bool val)
{
    sm_network_up = val;
}

bool CNetworkPC::IsNetworkUp()
{
    return sm_network_up;
}

bool CNetworkPC::InitNetwork()
{
    return true;
}

int CNetworkPC::_CheckError()
{
    return 0;
}

bool CNetworkPC::ShutdownNetwork()
{
    return true;
}

unsigned int CNetworkPC::Connect(unsigned int port, char *host)
{
    return 0;
}

unsigned int CNetworkPC::Disconnect(int socket_id)
{
    return 1;
}

int CNetworkPC::SendBytes(int socket_id, void *buffer, long unsigned int size)
{
    return 0;
}

int CNetworkPC::RecvBytes(int socket_id, void *buffer, long unsigned int size)
{
    return 0;
}
