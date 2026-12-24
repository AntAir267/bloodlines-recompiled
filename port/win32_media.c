/* Windows functions the game imports that AntiStatic's runtime lacks: sound, joystick and sockets.
   Stand-ins that
   report "not there"; candidates for the toolkit once the game shows what it needs. */
#include "runtime.h"
#include <string.h>
#define gptr(a) ((char *)(uintptr_t)(a))

enum {
    E_MMSYSERR_BADDEVICEID = 2,
    E_MMSYSERR_INVALHANDLE = 5,
    E_MMSYSERR_NODRIVER = 6,
    E_MMSYSERR_INVALPARAM = 11,
    E_JOYERR_PARMS = 165,
    E_JOYERR_UNPLUGGED = 167,
    E_MCIERR_UNSUPPORTED_FUNCTION = 274,
    E_WSAEINVAL = 10022,
    E_WSASYSNOTREADY = 10091,
    E_WSAENOTINITIALISED = 10093,
    E_SOCKET_ERROR = 0xFFFFFFFFu
};

static __thread uint32_t wsa_last_error;

static void zero_guest(uint32_t p, uint32_t n)
{
    if (p && n)
        memset(gptr(p), 0, n);
}

static void put32_guest(uint32_t p, uint32_t v)
{
    if (p)
        W32(p, v);
}

static void wsa_not_initialized(void)
{
    wsa_last_error = E_WSAENOTINITIALISED;
}

static uint32_t parse_inet_addr(const char *s)
{
    uint32_t part[4];
    const char *p = s;
    int i;

    if (!p)
        return 0xFFFFFFFFu;

    for (i = 0; i < 4; i++) {
        uint32_t v = 0;
        int digits = 0;

        while (*p >= '0' && *p <= '9') {
            v = v * 10u + (uint32_t)(*p - '0');
            if (v > 255u)
                return 0xFFFFFFFFu;
            p++;
            digits++;
        }
        if (!digits)
            return 0xFFFFFFFFu;
        part[i] = v;

        if (i < 3) {
            if (*p != '.')
                return 0xFFFFFFFFu;
            p++;
        }
    }

    if (*p != '\0')
        return 0xFFFFFFFFu;

    return part[0] | (part[1] << 8) | (part[2] << 16) | (part[3] << 24);
}

/* int WSAAPI WSAGetLastError(void); */
API(WS2_32, 111, 0)
{
    return wsa_last_error;
}

/* void WSAAPI WSASetLastError(int iError); */
API(WS2_32, 112, 1)
{
    wsa_last_error = ARG(0);
    return 0;
}

/* int WSAAPI recv(SOCKET s, char *buf, int len, int flags); */
API(WS2_32, 16, 4)
{
    wsa_not_initialized();
    return E_SOCKET_ERROR;
}

/* int WSAAPI recvfrom(SOCKET s, char *buf, int len, int flags, struct sockaddr *from, int *fromlen); */
API(WS2_32, 17, 6)
{
    zero_guest(ARG(4), 16);
    put32_guest(ARG(5), 0);
    wsa_not_initialized();
    return E_SOCKET_ERROR;
}

/* int WSAAPI send(SOCKET s, const char *buf, int len, int flags); */
API(WS2_32, 19, 4)
{
    wsa_not_initialized();
    return E_SOCKET_ERROR;
}

