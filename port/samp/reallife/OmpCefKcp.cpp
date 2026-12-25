#include "OmpCefKcp.h"

#include <algorithm>
#include <cstring>

namespace zonaapple { namespace ompcef {
namespace {

constexpr uint32_t kRtoNdl = 30;
constexpr uint32_t kRtoMin = 100;
constexpr uint32_t kRtoMax = 60000;
constexpr uint8_t kCmdPush = 81;
constexpr uint8_t kCmdAck = 82;
constexpr uint8_t kCmdWask = 83;
constexpr uint8_t kCmdWins = 84;
constexpr uint32_t kAskSend = 1;
constexpr uint32_t kAskTell = 2;
constexpr uint32_t kWndRcv = 128;
constexpr uint32_t kOverhead = 24;
constexpr uint32_t kDeadLink = 20;
constexpr uint32_t kThreshMin = 2;
constexpr uint32_t kProbeInit = 5000;
constexpr uint32_t kProbeLimit = 120000;

inline void put8(std::vector<uint8_t>& out, uint8_t v) {
    out.push_back(v);
}

inline void put16(std::vector<uint8_t>& out, uint16_t v) {
    out.push_back(static_cast<uint8_t>(v & 0xFF));
    out.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
}

inline void put32(std::vector<uint8_t>& out, uint32_t v) {
    out.push_back(static_cast<uint8_t>(v & 0xFF));
    out.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
    out.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
    out.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
}

inline uint16_t get16(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

inline uint32_t get32(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

inline void encodeSeg(std::vector<uint8_t>& out, uint32_t conv, uint8_t cmd,
                      uint8_t frg, uint16_t wnd, uint32_t ts, uint32_t sn,
                      uint32_t una, uint32_t len) {
    put32(out, conv);
    put8(out, cmd);
    put8(out, frg);
    put16(out, wnd);
    put32(out, ts);
    put32(out, sn);
    put32(out, una);
    put32(out, len);
}

} // namespace

Kcp::Kcp(uint32_t conv, OutputFn output)
    : conv_(conv), output_(std::move(output)) {}

void Kcp::setNodelay(bool nodelay, int intervalMs, int resend, bool nocwnd) {
    nodelay_ = nodelay ? 1 : 0;
    rxMinrto_ = nodelay ? kRtoNdl : kRtoMin;
    if (intervalMs >= 0) {
        if (intervalMs > 5000) intervalMs = 5000;
        else if (intervalMs < 10) intervalMs = 10;
        interval_ = static_cast<uint32_t>(intervalMs);
    }
    if (resend >= 0) fastresend_ = resend;
    nocwnd_ = nocwnd ? 1 : 0;
}

void Kcp::setWindowSize(uint32_t sndWnd, uint32_t rcvWnd) {
    if (sndWnd > 0) sndWnd_ = sndWnd;
    if (rcvWnd > 0) rcvWnd_ = std::max(rcvWnd, kWndRcv);
}

void Kcp::setMtu(uint32_t mtu) {
    if (mtu < 50 || mtu < kOverhead) return;
    mtu_ = mtu;
    mss_ = mtu - kOverhead;
}

int Kcp::send(const uint8_t* data, size_t len) {
    if (!data && len > 0) return -1;
    uint32_t count = (len <= mss_) ? 1u : static_cast<uint32_t>((len + mss_ - 1) / mss_);
    if (count >= kWndRcv) return -2;
    if (count == 0) count = 1;

    size_t offset = 0;
    size_t remaining = len;
    for (uint32_t i = 0; i < count; ++i) {
        size_t size = remaining > mss_ ? mss_ : remaining;
        Seg seg;
        seg.frg = static_cast<uint8_t>(count - i - 1);
        if (size > 0) {
            seg.data.assign(data + offset, data + offset + size);
        }
        sndQueue_.push_back(std::move(seg));
        offset += size;
        remaining -= size;
    }
    return 0;
}

int Kcp::peekSize() const {
    if (rcvQueue_.empty()) return -1;
    const Seg& first = rcvQueue_.front();
    if (first.frg == 0) return static_cast<int>(first.data.size());
    if (rcvQueue_.size() < static_cast<size_t>(first.frg) + 1) return -1;
    int length = 0;
    for (const auto& s : rcvQueue_) {
        length += static_cast<int>(s.data.size());
        if (s.frg == 0) break;
    }
    return length;
}

bool Kcp::recv(std::vector<uint8_t>& outMsg) {
    if (rcvQueue_.empty()) return false;
    int ps = peekSize();
    if (ps < 0) return false;
    bool recover = rcvQueue_.size() >= rcvWnd_;

    outMsg.clear();
    outMsg.reserve(static_cast<size_t>(ps));
    while (!rcvQueue_.empty()) {
        Seg seg = std::move(rcvQueue_.front());
        rcvQueue_.pop_front();
        outMsg.insert(outMsg.end(), seg.data.begin(), seg.data.end());
        if (seg.frg == 0) break;
    }

    moveRcvBufToQueue();
    if (rcvQueue_.size() < rcvWnd_ && recover) {
        probe_ |= kAskTell;
    }
    return true;
}

void Kcp::moveRcvBufToQueue() {
    while (!rcvBuf_.empty()) {
        auto& seg = rcvBuf_.front();
        if (seg.sn == rcvNxt_ && rcvQueue_.size() < rcvWnd_) {
            rcvQueue_.push_back(std::move(seg));
            rcvBuf_.pop_front();
            ++rcvNxt_;
        } else {
            break;
        }
    }
}

void Kcp::updateAck(int32_t rtt) {
    if (rxSrtt_ == 0) {
        rxSrtt_ = rtt;
        rxRttval_ = rtt / 2;
    } else {
        int32_t delta = rtt - rxSrtt_;
        if (delta < 0) delta = -delta;
        rxRttval_ = (3 * rxRttval_ + delta) / 4;
        rxSrtt_ = (7 * rxSrtt_ + rtt) / 8;
        if (rxSrtt_ < 1) rxSrtt_ = 1;
    }
    int32_t rto = rxSrtt_ + std::max<int32_t>(static_cast<int32_t>(interval_), 4 * rxRttval_);
    rxRto_ = static_cast<uint32_t>(
        std::min<int32_t>(static_cast<int32_t>(kRtoMax),
                          std::max<int32_t>(static_cast<int32_t>(rxMinrto_), rto)));
}

void Kcp::shrinkBuf() {
    if (!sndBuf_.empty()) sndUna_ = sndBuf_.front().sn;
    else sndUna_ = sndNxt_;
}

void Kcp::parseAck(uint32_t sn) {
    if (timediff(sn, sndUna_) < 0 || timediff(sn, sndNxt_) >= 0) return;
    for (auto it = sndBuf_.begin(); it != sndBuf_.end(); ++it) {
        if (sn == it->sn) {
            sndBuf_.erase(it);
            break;
        }
        if (timediff(sn, it->sn) < 0) break;
    }
}

void Kcp::parseUna(uint32_t una) {
    for (auto it = sndBuf_.begin(); it != sndBuf_.end();) {
        if (timediff(una, it->sn) > 0) it = sndBuf_.erase(it);
        else break;
    }
}

void Kcp::parseFastack(uint32_t sn, uint32_t ts) {
    if (timediff(sn, sndUna_) < 0 || timediff(sn, sndNxt_) >= 0) return;
    for (auto& seg : sndBuf_) {
        if (timediff(sn, seg.sn) < 0) break;
        if (sn != seg.sn && timediff(ts, seg.ts) >= 0) {
            ++seg.fastack;
        }
    }
}

void Kcp::parseData(Seg&& newseg) {
    uint32_t sn = newseg.sn;
    if (timediff(sn, rcvNxt_ + rcvWnd_) >= 0 || timediff(sn, rcvNxt_) < 0) return;

    bool repeat = false;
    auto insertPos = rcvBuf_.end();
    for (auto it = rcvBuf_.end(); it != rcvBuf_.begin();) {
        --it;
        if (it->sn == sn) {
            repeat = true;
            break;
        }
        if (timediff(sn, it->sn) > 0) {
            insertPos = std::next(it);
            break;
        }
        insertPos = it;
    }
    if (rcvBuf_.empty()) insertPos = rcvBuf_.begin();

    if (!repeat) {
        rcvBuf_.insert(insertPos, std::move(newseg));
    }
    moveRcvBufToQueue();
}

int Kcp::input(const uint8_t* data, size_t size) {
    if (!data || size < kOverhead) return -1;
    uint32_t prevUna = sndUna_;
    size_t off = 0;
    int flag = 0;
    uint32_t maxack = 0;
    uint32_t latestTs = 0;

    while (size >= kOverhead) {
        uint32_t convVal = get32(data + off);
        if (convVal != conv_) return -1;
        uint8_t cmd = data[off + 4];
        uint8_t frg = data[off + 5];
        uint16_t wnd = get16(data + off + 6);
        uint32_t ts = get32(data + off + 8);
        uint32_t sn = get32(data + off + 12);
        uint32_t una = get32(data + off + 16);
        uint32_t len = get32(data + off + 20);
        off += kOverhead;
        size -= kOverhead;

        if (size < len) return -2;
        if (cmd != kCmdPush && cmd != kCmdAck && cmd != kCmdWask && cmd != kCmdWins) return -3;

        rmtWnd_ = wnd;
        parseUna(una);
        shrinkBuf();

        if (cmd == kCmdAck) {
            if (timediff(current_, ts) >= 0) {
                updateAck(timediff(current_, ts));
            }
            parseAck(sn);
            shrinkBuf();
            if (flag == 0) {
                flag = 1;
                maxack = sn;
                latestTs = ts;
            } else if (timediff(sn, maxack) > 0 && timediff(ts, latestTs) > 0) {
                maxack = sn;
                latestTs = ts;
            }
        } else if (cmd == kCmdPush) {
            if (timediff(sn, rcvNxt_ + rcvWnd_) < 0) {
                acklist_.push_back(Ack{sn, ts});
                if (timediff(sn, rcvNxt_) >= 0) {
                    Seg seg;
                    seg.conv = convVal;
                    seg.cmd = cmd;
                    seg.frg = frg;
                    seg.wnd = wnd;
                    seg.ts = ts;
                    seg.sn = sn;
                    seg.una = una;
                    if (len > 0) seg.data.assign(data + off, data + off + len);
                    parseData(std::move(seg));
                }
            }
        } else if (cmd == kCmdWask) {
            probe_ |= kAskTell;
        }

        off += len;
        size -= len;
    }

    if (flag != 0) parseFastack(maxack, latestTs);

    if (timediff(sndUna_, prevUna) > 0) {
        if (cwnd_ < rmtWnd_) {
            uint32_t mssVal = mss_;
            if (cwnd_ < ssthresh_) {
                ++cwnd_;
                incr_ += mssVal;
            } else {
                if (incr_ < mssVal) incr_ = mssVal;
                incr_ += (mssVal * mssVal) / incr_ + (mssVal / 16);
                if ((cwnd_ + 1) * mssVal <= incr_) {
                    cwnd_ = (incr_ + mssVal - 1) / (mssVal > 0 ? mssVal : 1);
                }
            }
            if (cwnd_ > rmtWnd_) {
                cwnd_ = rmtWnd_;
                incr_ = rmtWnd_ * mssVal;
            }
        }
    }
    return 0;
}

uint16_t Kcp::wndUnused() const {
    if (rcvQueue_.size() < rcvWnd_) {
        return static_cast<uint16_t>(rcvWnd_ - rcvQueue_.size());
    }
    return 0;
}

void Kcp::emitBuffer(std::vector<uint8_t>& buf) {
    if (!buf.empty() && output_) {
        output_(buf.data(), buf.size());
    }
    buf.clear();
}

void Kcp::flush() {
    if (!updated_) return;
    uint32_t cur = current_;
    std::vector<uint8_t> buf;
    buf.reserve(mtu_);
    uint32_t priorCwnd = cwnd_;

    uint16_t tmplWnd = wndUnused();
    uint32_t tmplUna = rcvNxt_;

    // Flush ACKs
    std::vector<Ack> acks = std::move(acklist_);
    acklist_.clear();
    for (const auto& a : acks) {
        if (buf.size() + kOverhead > mtu_) emitBuffer(buf);
        encodeSeg(buf, conv_, kCmdAck, 0, tmplWnd, a.ts, a.sn, tmplUna, 0);
    }

    // Window probe
    if (rmtWnd_ == 0) {
        if (probeWait_ == 0) {
            probeWait_ = kProbeInit;
            tsProbe_ = cur + probeWait_;
        } else if (timediff(cur, tsProbe_) >= 0) {
            if (probeWait_ < kProbeInit) probeWait_ = kProbeInit;
            probeWait_ += probeWait_ / 2;
            if (probeWait_ > kProbeLimit) probeWait_ = kProbeLimit;
            tsProbe_ = cur + probeWait_;
            probe_ |= kAskSend;
        }
    } else {
        tsProbe_ = 0;
        probeWait_ = 0;
    }

    if (probe_ & kAskSend) {
        if (buf.size() + kOverhead > mtu_) emitBuffer(buf);
        encodeSeg(buf, conv_, kCmdWask, 0, tmplWnd, 0, 0, tmplUna, 0);
    }
    if (probe_ & kAskTell) {
        if (buf.size() + kOverhead > mtu_) emitBuffer(buf);
        encodeSeg(buf, conv_, kCmdWins, 0, tmplWnd, 0, 0, tmplUna, 0);
    }
    probe_ = 0;

    uint32_t cwndVal = std::min(sndWnd_, rmtWnd_);
    if (nocwnd_ == 0) cwndVal = std::min(cwnd_, cwndVal);

    while (timediff(sndNxt_, sndUna_ + cwndVal) < 0 && !sndQueue_.empty()) {
        Seg seg = std::move(sndQueue_.front());
        sndQueue_.pop_front();
        seg.conv = conv_;
        seg.cmd = kCmdPush;
        seg.wnd = tmplWnd;
        seg.ts = cur;
        seg.sn = sndNxt_++;
        seg.una = rcvNxt_;
        seg.resendts = cur;
        seg.rto = rxRto_;
        seg.fastack = 0;
        seg.xmit = 0;
        sndBuf_.push_back(std::move(seg));
    }

    uint32_t resent = (fastresend_ > 0) ? static_cast<uint32_t>(fastresend_) : 0xFFFFFFFFu;
    uint32_t rtomin = (nodelay_ == 0) ? (rxRto_ >> 3) : 0;

    int change = 0;
    bool lost = false;
    for (auto& seg : sndBuf_) {
        bool needsend = false;
        if (seg.xmit == 0) {
            needsend = true;
            ++seg.xmit;
            seg.rto = rxRto_;
            seg.resendts = cur + seg.rto + rtomin;
        } else if (timediff(cur, seg.resendts) >= 0) {
            needsend = true;
            ++seg.xmit;
            ++xmit_;
            if (nodelay_ == 0) {
                seg.rto += std::max(seg.rto, rxRto_);
            } else {
                uint32_t step = (nodelay_ < 2) ? seg.rto : rxRto_;
                seg.rto += step / 2;
            }
            seg.resendts = cur + seg.rto;
            lost = true;
        } else if (seg.fastack >= resent) {
            if (seg.xmit <= fastlimit_ || fastlimit_ == 0) {
                needsend = true;
                ++seg.xmit;
                seg.fastack = 0;
                seg.resendts = cur + seg.rto;
                ++change;
            }
        }

        if (needsend) {
            seg.ts = cur;
            seg.wnd = tmplWnd;
            seg.una = rcvNxt_;
            size_t need = kOverhead + seg.data.size();
            if (buf.size() + need > mtu_) emitBuffer(buf);
            encodeSeg(buf, seg.conv, seg.cmd, seg.frg, seg.wnd, seg.ts,
                      seg.sn, seg.una, static_cast<uint32_t>(seg.data.size()));
            if (!seg.data.empty()) {
                buf.insert(buf.end(), seg.data.begin(), seg.data.end());
            }
            if (seg.xmit >= kDeadLink) state_ = -1;
        }
    }

    emitBuffer(buf);

    if (change != 0) {
        uint32_t inflight = sndNxt_ - sndUna_;
        ssthresh_ = std::max(kThreshMin, inflight / 2);
        cwnd_ = ssthresh_ + (fastresend_ > 0 ? static_cast<uint32_t>(fastresend_) : 0);
        incr_ = cwnd_ * mss_;
    }
    if (lost) {
        ssthresh_ = std::max(kThreshMin, priorCwnd / 2);
        cwnd_ = 1;
        incr_ = mss_;
    }
    if (cwnd_ < 1) {
        cwnd_ = 1;
        incr_ = mss_;
    }
}

void Kcp::sendProbe() {
    probe_ |= kAskSend;
    flush();
}

void Kcp::update(uint32_t nowMs) {
    current_ = nowMs;
    if (!updated_) {
        updated_ = true;
        tsFlush_ = current_;
    }
    int32_t slap = timediff(current_, tsFlush_);
    if (slap >= 10000 || slap < -10000) {
        tsFlush_ = current_;
        slap = 0;
    }
    if (slap >= 0) {
        tsFlush_ += interval_;
        if (timediff(current_, tsFlush_) >= 0) {
            tsFlush_ = current_ + interval_;
        }
        flush();
    }
}

} } // namespace zonaapple::ompcef
