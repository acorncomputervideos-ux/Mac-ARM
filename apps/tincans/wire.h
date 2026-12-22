#pragma once
/*
 * Tin Cans' one conversation with a service, a step at a time, so that
 * nothing else waits (0.82; original code). It uses only the Net... calls
 * and TickCount: tests/host/test_wire.c runs it on a PC against a server
 * that speaks as the real ones do. What comes of it goes to wire_words,
 * wire_failed and wire_over, which the includer has.
 */
#include "apps/tincans/talk.h"

enum { N_IDLE, N_SCRIPT, N_LOOK, N_JOIN, N_SEND, N_HEAR };
static struct {
    int step, who, conn, sent, len;
    bool tls, begun;
    uint32_t since, due, ip;
    char host[80], script[FR_SAY];
    uint16_t port;
} net = { .conn = -1 };
static char request[80000];
static struct tk_in in;

static void hang_up(void)
{
    if (net.conn >= 0) {
        if (net.tls)
            NetTLSClose(net.conn);
        else
            NetTCPAbort(net.conn);
    }
    net.conn = -1;
    net.step = N_IDLE;
    memset(request, 0, sizeof request);         /* the key was in it */
}
static void wire_begin(const struct tk_ask *a)
{
    net.len = tk_request(a, request, sizeof request);
    if (net.len < 0) {
        wire_failed("That could not be sent. Look at the address, the model and the key in Settings, or clear a very long conversation.");
        return;
    }
    NetInfo ni;
    NetGetInfo(&ni);
    if (!ni.ready) {
        wire_failed("This computer is not connected to a network. See the Network control panel.");
        return;
    }
    net.tls = a->service == TK_CLAUDE;
    net.port = net.tls ? 443 : 80;
    ksnprintf(net.host, sizeof net.host, "%s", a->host);
    for (char *p = net.host; !net.tls && *p; p++)
        if (*p == ':') {
            *p = 0;
            int v = 0;
            while (*++p >= '0' && *p <= '9')
                v = MIN(v * 10 + *p - '0', 70000);
            net.port = (uint16_t)v;
            break;
        }
    net.sent = 0;
    net.begun = false;
    net.since = TickCount();
    tk_begin(&in, a->service);
    if (net.tls) {
        net.conn = NetTLSConnect(net.host, net.port);
        if (net.conn < 0) {
            wire_failed(NetTLSErrorText(net.conn));
            return;
        }
        net.step = N_JOIN;
    } else {
        net.step = N_LOOK;
    }
}
static void wire_step(void)
{
    static char buf[4096], say[TK_SAY];
    uint32_t now = TickCount();
    switch (net.step) {
    case N_LOOK: {
        int e = NetParseAddress(net.host, &net.ip) ? 0 : NetLookup(net.host, &net.ip);
        if (e == E_AGAIN && (int32_t)(now - net.since) < 15 * 60)
            return;
        if (e || (net.conn = NetTCPConnect(net.ip, net.port)) < 0) {
            wire_failed("The server's address could not be found. Look at it in Settings.");
            return;
        }
        net.step = N_JOIN;
        return;
    }
    case N_JOIN: {
        int s = net.tls ? NetTLSState(net.conn) : NetTCPState(net.conn) == kNetEstablished ? 1 : NetTCPState(net.conn) == kNetClosed ? E_CONNREFUSED : 0;
        if (s < 0)
            wire_failed(net.tls ? NetTLSErrorText(s) : "The server refused the connection. Is it running, and does it listen to other computers?");
        else if (s)
            net.step = N_SEND;
        else if ((int32_t)(now - net.since) > 45 * 60)
            wire_failed("There was no answer.");
        return;
    }
    case N_SEND:
        while (net.sent < net.len) {
            int k = net.tls ? NetTLSSend(net.conn, request + net.sent, net.len - net.sent) : NetTCPSend(net.conn, request + net.sent, net.len - net.sent);
            if (k == E_AGAIN || k == 0)
                break;
            if (k < 0) {
                wire_failed("The connection broke while the message was being sent.");
                return;
            }
            net.sent += k;
            net.since = now;
        }
        if (net.sent == net.len)
            net.step = N_HEAR;
        else if ((int32_t)(now - net.since) > 30 * 60)
            wire_failed("The message could not be sent.");
        return;
    case N_HEAR:
        for (int turn = 0; turn < 8; turn++) {
            int k = net.tls ? NetTLSReceive(net.conn, buf, sizeof buf) : NetTCPReceive(net.conn, buf, sizeof buf), said;
            if (k == E_AGAIN)
                break;
            for (int i = 0; i < k && in.state == TK_BUSY && in.part != 5;) {
                i += tk_feed(&in, buf + i, k - i, say, sizeof say, &said);
                wire_words(say, said);
            }
            if (k <= 0 || in.state != TK_BUSY || in.part == 5) {
                wire_over();
                return;
            }
        }
        if ((int32_t)(now - net.since) > (net.begun ? 60 : 240) * 60) {          /* a model at home may take minutes to wake */
            in.state = TK_CUT;
            wire_over();
        }
        return;
    }
}
