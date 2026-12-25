#pragma once

#include <cstdint>
#include <deque>
#include <functional>
#include <list>
#include <vector>

namespace zonaapple { namespace ompcef {

// Reliable UDP KCP transport (skywind3000/kcp wire-compatible, matching
// aurora-mp/omp-cef server plugin and Android Kcp.java).
// Not thread-safe: callers must synchronize access with a mutex.
class Kcp {
public:
    using OutputFn = std::function<void(const uint8_t* data, size_t len)>;

    Kcp(uint32_t conv, OutputFn output);

    uint32_t conv() const { return conv_; }
    bool isDead() const { return state_ < 0; }
    size_t waitSnd() const { return sndBuf_.size() + sndQueue_.size(); }
    uint32_t rcvNxt() const { return rcvNxt_; }
    size_t rcvBufSize() const { return rcvBuf_.size(); }
    size_t rcvQueueSize() const { return rcvQueue_.size(); }
    uint32_t sndUna() const { return sndUna_; }
    uint32_t sndNxt() const { return sndNxt_; }
    uint32_t rmtWnd() const { return rmtWnd_; }
    void sendProbe();
    void setNodelay(bool nodelay, int intervalMs, int resend, bool nocwnd);
    void setWindowSize(uint32_t sndWnd, uint32_t rcvWnd);
    void setMtu(uint32_t mtu);

    int send(const uint8_t* data, size_t len);
    int input(const uint8_t* data, size_t len);
    bool recv(std::vector<uint8_t>& outMsg);
    void update(uint32_t nowMs);
    void flush();

private:
    struct Seg {
        uint32_t conv = 0;
        uint8_t cmd = 0;
        uint8_t frg = 0;
        uint16_t wnd = 0;
        uint32_t ts = 0;
        uint32_t sn = 0;
        uint32_t una = 0;
        uint32_t resendts = 0;
        uint32_t rto = 0;
        uint32_t fastack = 0;
        uint32_t xmit = 0;
        std::vector<uint8_t> data;
    };

    struct Ack {
        uint32_t sn = 0;
        uint32_t ts = 0;
    };

    int peekSize() const;
    void moveRcvBufToQueue();
    void updateAck(int32_t rtt);
    void shrinkBuf();
    void parseAck(uint32_t sn);
    void parseUna(uint32_t una);
    void parseFastack(uint32_t sn, uint32_t ts);
    void parseData(Seg&& newseg);
    uint16_t wndUnused() const;
    void emitBuffer(std::vector<uint8_t>& buf);

    static inline int32_t timediff(uint32_t later, uint32_t earlier) {
        return static_cast<int32_t>(later - earlier);
    }

    uint32_t conv_ = 0;
    OutputFn output_;

    uint32_t mtu_ = 1400;
    uint32_t mss_ = 1400 - 24;
    int state_ = 0;

    uint32_t sndUna_ = 0;
    uint32_t sndNxt_ = 0;
    uint32_t rcvNxt_ = 0;

    int32_t rxRttval_ = 0;
    int32_t rxSrtt_ = 0;
    uint32_t rxRto_ = 200;
    uint32_t rxMinrto_ = 100;

    uint32_t sndWnd_ = 32;
    uint32_t rcvWnd_ = 128;
    uint32_t rmtWnd_ = 128;
    uint32_t cwnd_ = 0;
    uint32_t incr_ = 0;
    uint32_t probe_ = 0;

    uint32_t current_ = 0;
    uint32_t interval_ = 100;
    uint32_t tsFlush_ = 100;
    bool updated_ = false;

    uint32_t tsProbe_ = 0;
    uint32_t probeWait_ = 0;

    uint32_t ssthresh_ = 2;
    int fastresend_ = 0;
    uint32_t fastlimit_ = 5;
    int nocwnd_ = 0;
    int nodelay_ = 0;
    uint32_t xmit_ = 0;

    std::deque<Seg> sndQueue_;
    std::deque<Seg> rcvQueue_;
    std::list<Seg> sndBuf_;
    std::list<Seg> rcvBuf_;
    std::vector<Ack> acklist_;
};

} } // namespace zonaapple::ompcef
