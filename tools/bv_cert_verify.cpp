/*
 * bv-cert-verify — Standalone MIT Open-Source Verifier for `.bvcert` v1.0
 *
 * Zero external dependencies (pure C++20 standard library + built-in FIPS-180-4 SHA-256).
 * Portable x86-64-v3 (AVX2-safe, ZMM = 0, k0-k7 = 0). Offline, deterministic, < 1 ms/cert.
 *
 * SPDX-License-Identifier: MIT
 */

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace bvcert {

// ============================================================================
// Built-In FIPS-180-4 SHA-256 (Zero External Dependencies)
// ============================================================================
class Sha256 {
public:
    Sha256() noexcept { reset(); }

    void reset() noexcept {
        state_[0] = 0x6a09e667u;
        state_[1] = 0xbb67ae85u;
        state_[2] = 0x3c6ef372u;
        state_[3] = 0xa54ff53au;
        state_[4] = 0x510e527fu;
        state_[5] = 0x9b05688cu;
        state_[6] = 0x1f83d9abu;
        state_[7] = 0x5be0cd19u;
        bit_len_ = 0;
        buf_len_ = 0;
    }

    void update(const uint8_t* data, size_t len) noexcept {
        for (size_t i = 0; i < len; ++i) {
            buf_[buf_len_++] = data[i];
            if (buf_len_ == 64) {
                transform(buf_);
                bit_len_ += 512;
                buf_len_ = 0;
            }
        }
    }

    void update(std::string_view sv) noexcept {
        update(reinterpret_cast<const uint8_t*>(sv.data()), sv.size());
    }

    std::array<uint8_t, 32> digest() noexcept {
        uint64_t total_bits = bit_len_ + static_cast<uint64_t>(buf_len_) * 8ULL;
        buf_[buf_len_++] = 0x80u;
        if (buf_len_ > 56) {
            while (buf_len_ < 64) buf_[buf_len_++] = 0x00u;
            transform(buf_);
            buf_len_ = 0;
        }
        while (buf_len_ < 56) buf_[buf_len_++] = 0x00u;
        for (int i = 7; i >= 0; --i) {
            buf_[buf_len_++] = static_cast<uint8_t>((total_bits >> (i * 8)) & 0xFFu);
        }
        transform(buf_);

        std::array<uint8_t, 32> out{};
        for (int i = 0; i < 8; ++i) {
            out[i * 4 + 0] = static_cast<uint8_t>((state_[i] >> 24) & 0xFFu);
            out[i * 4 + 1] = static_cast<uint8_t>((state_[i] >> 16) & 0xFFu);
            out[i * 4 + 2] = static_cast<uint8_t>((state_[i] >> 8) & 0xFFu);
            out[i * 4 + 3] = static_cast<uint8_t>((state_[i] >> 0) & 0xFFu);
        }
        return out;
    }

    static std::string to_hex(const std::array<uint8_t, 32>& d) {
        static constexpr char kHex[] = "0123456789abcdef";
        std::string s(64, '0');
        for (size_t i = 0; i < 32; ++i) {
            s[i * 2 + 0] = kHex[(d[i] >> 4) & 0x0Fu];
            s[i * 2 + 1] = kHex[d[i] & 0x0Fu];
        }
        return s;
    }

    static std::string hash_hex(std::string_view sv) {
        Sha256 h;
        h.update(sv);
        return to_hex(h.digest());
    }

    static std::array<uint8_t, 32> hash_raw(const uint8_t* data, size_t len) noexcept {
        Sha256 h;
        h.update(data, len);
        return h.digest();
    }

private:
    static inline uint32_t rotr(uint32_t x, uint32_t n) noexcept {
        return (x >> n) | (x << (32u - n));
    }

    void transform(const uint8_t block[64]) noexcept {
        static constexpr uint32_t K[64] = {
            0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u,
            0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
            0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u,
            0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
            0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu,
            0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
            0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u,
            0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
            0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u,
            0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
            0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u,
            0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
            0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u,
            0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
            0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
            0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
        };

        uint32_t w[64];
        for (int i = 0; i < 16; ++i) {
            w[i] = (static_cast<uint32_t>(block[i * 4 + 0]) << 24) |
                   (static_cast<uint32_t>(block[i * 4 + 1]) << 16) |
                   (static_cast<uint32_t>(block[i * 4 + 2]) << 8)  |
                   (static_cast<uint32_t>(block[i * 4 + 3]));
        }
        for (int i = 16; i < 64; ++i) {
            uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }

        uint32_t a = state_[0], b = state_[1], c = state_[2], d = state_[3];
        uint32_t e = state_[4], f = state_[5], g = state_[6], h = state_[7];

        for (int i = 0; i < 64; ++i) {
            uint32_t S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
            uint32_t ch = (e & f) ^ ((~e) & g);
            uint32_t temp1 = h + S1 + ch + K[i] + w[i];
            uint32_t S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
            uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            uint32_t temp2 = S0 + maj;

            h = g; g = f; f = e; e = d + temp1;
            d = c; c = b; b = a; a = temp1 + temp2;
        }

        state_[0] += a; state_[1] += b; state_[2] += c; state_[3] += d;
        state_[4] += e; state_[5] += f; state_[6] += g; state_[7] += h;
    }

    uint32_t state_[8]{};
    uint64_t bit_len_ = 0;
    uint8_t  buf_[64]{};
    size_t   buf_len_ = 0;
};

// ============================================================================
// Strict Parsing & Validation Helpers
// ============================================================================
static inline bool is_lower_hex64(std::string_view s) noexcept {
    if (s.size() != 64) return false;
    for (char c : s) {
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    }
    return true;
}

static inline bool hex64_to_bytes(std::string_view s, std::array<uint8_t, 32>& out) noexcept {
    if (!is_lower_hex64(s)) return false;
    auto nib = [](char c) -> uint8_t {
        return (c <= '9') ? static_cast<uint8_t>(c - '0')
                          : static_cast<uint8_t>(10 + (c - 'a'));
    };
    for (size_t i = 0; i < 32; ++i) {
        out[i] = static_cast<uint8_t>((nib(s[i * 2]) << 4) | nib(s[i * 2 + 1]));
    }
    return true;
}

static inline bool parse_u64_strict(std::string_view s, uint64_t& out) noexcept {
    if (s.empty() || s.size() > 20) return false;
    if (s.size() > 1 && s[0] == '0') return false; // canonical base-10 (no leading zeros)
    uint64_t v = 0;
    for (char c : s) {
        if (c < '0' || c > '9') return false;
        uint64_t d = static_cast<uint64_t>(c - '0');
        if (v > (std::numeric_limits<uint64_t>::max() - d) / 10ULL) return false;
        v = v * 10ULL + d;
    }
    out = v;
    return true;
}

static inline bool parse_u32_strict(std::string_view s, uint32_t& out) noexcept {
    uint64_t v = 0;
    if (!parse_u64_strict(s, v) || v > std::numeric_limits<uint32_t>::max()) return false;
    out = static_cast<uint32_t>(v);
    return true;
}

static inline bool parse_bool_strict(std::string_view s, bool& out) noexcept {
    if (s == "true" || s == "1") { out = true; return true; }
    if (s == "false" || s == "0") { out = false; return true; }
    return false;
}

static inline bool is_printable_token(std::string_view s) noexcept {
    if (s.empty()) return false;
    for (unsigned char c : s) {
        if (c <= 0x20u || c >= 0x7Fu) return false;
    }
    return true;
}

static inline bool is_printable_line(std::string_view s) noexcept {
    if (s.empty()) return false;
    for (unsigned char c : s) {
        if (c < 0x20u || c == 0x7Fu) return false;
    }
    return true;
}

// ============================================================================
// Strict Single-Line Canonical JSON Validator (Sorted Keys Enforced!)
// ============================================================================
class CanonicalJsonValidator {
public:
    explicit CanonicalJsonValidator(std::string_view s) noexcept : s_(s), pos_(0) {}

    bool validate(std::string& err) {
        if (s_.empty()) { err = "empty JSON"; return false; }
        if (!parse_value(0, err)) return false;
        skip_ws();
        if (pos_ != s_.size()) {
            err = "trailing characters in INPUTS_CANONICAL_JSON";
            return false;
        }
        return true;
    }

private:
    static constexpr int kMaxDepth = 32;

    void skip_ws() noexcept {
        while (pos_ < s_.size() && (s_[pos_] == ' ' || s_[pos_] == '\t')) ++pos_;
    }

    bool parse_value(int depth, std::string& err) {
        if (depth > kMaxDepth) { err = "JSON nesting depth exceeded"; return false; }
        skip_ws();
        if (pos_ >= s_.size()) { err = "unexpected end of JSON"; return false; }
        char c = s_[pos_];
        if (c == '{') return parse_object(depth + 1, err);
        if (c == '[') return parse_array(depth + 1, err);
        if (c == '"') { std::string tmp; return parse_string(tmp, err); }
        if (c == 't') return parse_literal("true", err);
        if (c == 'f') return parse_literal("false", err);
        if (c == 'n') return parse_literal("null", err);
        if (c == '-' || (c >= '0' && c <= '9')) return parse_number(err);
        err = "unexpected character in JSON value";
        return false;
    }

    bool parse_literal(std::string_view lit, std::string& err) {
        if (s_.substr(pos_, lit.size()) != lit) {
            err = "invalid JSON literal";
            return false;
        }
        pos_ += lit.size();
        return true;
    }

    bool parse_string(std::string& out, std::string& err) {
        out.clear();
        if (pos_ >= s_.size() || s_[pos_] != '"') { err = "expected '\"'"; return false; }
        ++pos_;
        while (pos_ < s_.size()) {
            unsigned char c = static_cast<unsigned char>(s_[pos_++]);
            if (c == '"') return true;
            if (c < 0x20u) { err = "unescaped control character in JSON string"; return false; }
            if (c == '\\') {
                if (pos_ >= s_.size()) { err = "truncated escape in JSON string"; return false; }
                char esc = s_[pos_++];
                switch (esc) {
                    case '"': case '\\': case '/': case 'b': case 'f': case 'n': case 'r': case 't':
                        out.push_back('\\');
                        out.push_back(esc);
                        break;
                    case 'u': {
                        if (pos_ + 4 > s_.size()) { err = "truncated \\u escape"; return false; }
                        for (int k = 0; k < 4; ++k) {
                            char h = s_[pos_++];
                            bool ok = (h >= '0' && h <= '9') || (h >= 'a' && h <= 'f') || (h >= 'A' && h <= 'F');
                            if (!ok) { err = "invalid hex in \\u escape"; return false; }
                            out.push_back(h);
                        }
                        break;
                    }
                    default:
                        err = "invalid JSON escape character";
                        return false;
                }
            } else {
                out.push_back(static_cast<char>(c));
            }
        }
        err = "unterminated JSON string";
        return false;
    }

    bool parse_number(std::string& err) {
        if (pos_ < s_.size() && s_[pos_] == '-') ++pos_;
        if (pos_ >= s_.size()) { err = "incomplete JSON number"; return false; }
        if (s_[pos_] == '0') {
            ++pos_;
            if (pos_ < s_.size() && s_[pos_] >= '0' && s_[pos_] <= '9') {
                err = "leading zero in JSON number";
                return false;
            }
        } else if (s_[pos_] >= '1' && s_[pos_] <= '9') {
            while (pos_ < s_.size() && s_[pos_] >= '0' && s_[pos_] <= '9') ++pos_;
        } else {
            err = "invalid JSON number";
            return false;
        }
        if (pos_ < s_.size() && s_[pos_] == '.') {
            ++pos_;
            if (pos_ >= s_.size() || s_[pos_] < '0' || s_[pos_] > '9') {
                err = "invalid fraction in JSON number";
                return false;
            }
            while (pos_ < s_.size() && s_[pos_] >= '0' && s_[pos_] <= '9') ++pos_;
        }
        if (pos_ < s_.size() && (s_[pos_] == 'e' || s_[pos_] == 'E')) {
            ++pos_;
            if (pos_ < s_.size() && (s_[pos_] == '+' || s_[pos_] == '-')) ++pos_;
            if (pos_ >= s_.size() || s_[pos_] < '0' || s_[pos_] > '9') {
                err = "invalid exponent in JSON number";
                return false;
            }
            while (pos_ < s_.size() && s_[pos_] >= '0' && s_[pos_] <= '9') ++pos_;
        }
        return true;
    }

    bool parse_array(int depth, std::string& err) {
        ++pos_; // skip '['
        skip_ws();
        if (pos_ < s_.size() && s_[pos_] == ']') { ++pos_; return true; }
        while (true) {
            if (!parse_value(depth, err)) return false;
            skip_ws();
            if (pos_ >= s_.size()) { err = "unterminated JSON array"; return false; }
            if (s_[pos_] == ']') { ++pos_; return true; }
            if (s_[pos_] != ',') { err = "expected ',' or ']' in JSON array"; return false; }
            ++pos_;
        }
    }

    bool parse_object(int depth, std::string& err) {
        ++pos_; // skip '{'
        skip_ws();
        if (pos_ < s_.size() && s_[pos_] == '}') { ++pos_; return true; }
        std::string prev_key;
        bool has_prev = false;
        while (true) {
            skip_ws();
            std::string key;
            if (!parse_string(key, err)) return false;
            if (has_prev && !(prev_key < key)) {
                err = "INPUTS_CANONICAL_JSON object keys are not strictly sorted/unique";
                return false;
            }
            prev_key = std::move(key);
            has_prev = true;
            skip_ws();
            if (pos_ >= s_.size() || s_[pos_] != ':') {
                err = "expected ':' in JSON object";
                return false;
            }
            ++pos_;
            if (!parse_value(depth, err)) return false;
            skip_ws();
            if (pos_ >= s_.size()) { err = "unterminated JSON object"; return false; }
            if (s_[pos_] == '}') { ++pos_; return true; }
            if (s_[pos_] != ',') { err = "expected ',' or '}' in JSON object"; return false; }
            ++pos_;
        }
    }

    std::string_view s_;
    size_t pos_;
};

// ============================================================================
// Verification Result & Exact `.bvcert` v1.0 Zero-Trust Verifier
// ============================================================================
enum class VerifyCode : int {
    OK               = 0,
    TAMPER_DETECTED  = 40,
    VERIFY_FAILED    = 43
};

struct VerifyResult {
    VerifyCode  code = VerifyCode::VERIFY_FAILED;
    std::string error;
    std::string capsule_id;
    std::string obligation_id;
    std::string operation;
    std::string routing_regime;
    std::string soundness_level;
    std::string owkd_tier;
    std::string witness_type;
    std::string payload_sha256;
    double      elapsed_us = 0.0;
};

static bool parse_kv_payload(std::string_view payload,
                             std::unordered_map<std::string, std::string>& kv,
                             std::string& err) {
    kv.clear();
    if (payload.empty()) {
        err = "empty WITNESS_PAYLOAD";
        return false;
    }
    char delim = ' ';
    if (payload.find(' ') == std::string_view::npos && payload.find(';') != std::string_view::npos) {
        delim = ';';
    }
    size_t start = 0;
    while (start <= payload.size()) {
        size_t end = payload.find(delim, start);
        if (end == std::string_view::npos) end = payload.size();
        std::string_view tok = payload.substr(start, end - start);
        if (tok.empty()) {
            err = "malformed empty token / duplicate delimiter in WITNESS_PAYLOAD";
            return false;
        }
        size_t eq = tok.find('=');
        if (eq == std::string_view::npos || eq == 0) {
            err = "token missing key=val syntax in WITNESS_PAYLOAD";
            return false;
        }
        std::string key(tok.substr(0, eq));
        std::string val(tok.substr(eq + 1));
        if (!is_printable_token(key)) {
            err = "invalid key characters in WITNESS_PAYLOAD";
            return false;
        }
        if (kv.find(key) != kv.end()) {
            err = "duplicate key in WITNESS_PAYLOAD: " + key;
            return false;
        }
        kv.emplace(std::move(key), std::move(val));
        if (end == payload.size()) break;
        start = end + 1;
    }
    return !kv.empty();
}

static bool parse_u32_list_strict_sorted(std::string_view raw,
                                         std::vector<uint32_t>& out,
                                         std::string& err) {
    out.clear();
    if (raw.empty() || raw == "none" || raw == "[]" || raw == "empty") return true;
    if (raw.size() >= 2 && raw.front() == '[' && raw.back() == ']') {
        raw = raw.substr(1, raw.size() - 2);
        if (raw.empty()) return true;
    }
    size_t start = 0;
    while (start <= raw.size()) {
        size_t end = raw.find(',', start);
        if (end == std::string_view::npos) end = raw.size();
        std::string_view item = raw.substr(start, end - start);
        uint32_t v = 0;
        if (!parse_u32_strict(item, v)) {
            err = "invalid uint32 element in sorted ID list";
            return false;
        }
        if (!out.empty() && v <= out.back()) {
            err = "CAUSAL_FOOTPRINT_DISJOINT list is not strictly ascending/unique";
            return false;
        }
        out.push_back(v);
        if (end == raw.size()) break;
        start = end + 1;
    }
    return true;
}

static bool verify_causal_footprint_witness(const std::unordered_map<std::string, std::string>& kv,
                                            std::string& err) {
    auto it_supp = kv.find("supp");
    auto it_delta = kv.find("delta");
    if (it_supp == kv.end() || it_delta == kv.end()) {
        err = "CAUSAL_FOOTPRINT_DISJOINT missing required supp= or delta=";
        return false;
    }
    std::vector<uint32_t> supp, delta;
    if (!parse_u32_list_strict_sorted(it_supp->second, supp, err)) return false;
    if (!parse_u32_list_strict_sorted(it_delta->second, delta, err)) return false;

    // Exact O(|supp| + |delta|) two-pointer disjointness check
    size_t i = 0, j = 0;
    while (i < supp.size() && j < delta.size()) {
        if (supp[i] == delta[j]) {
            err = "CAUSAL_FOOTPRINT_DISJOINT failed: non-empty intersection supp cap delta";
            return false;
        }
        if (supp[i] < delta[j]) ++i; else ++j;
    }
    if (auto it_dis = kv.find("disjoint"); it_dis != kv.end()) {
        bool dis = false;
        if (!parse_bool_strict(it_dis->second, dis) || !dis) {
            err = "CAUSAL_FOOTPRINT_DISJOINT declared disjoint=false";
            return false;
        }
    }
    return true;
}

static bool verify_merkle_page_witness(const std::unordered_map<std::string, std::string>& kv,
                                       std::string_view expected_root_hex,
                                       VerifyCode& fail_code,
                                       std::string& err) {
    auto it_pid = kv.find("page_id");
    auto it_psha = kv.find("page_sha256");
    if (it_pid == kv.end() || it_psha == kv.end()) {
        err = "MERKLE_PAGE_PROOF missing required page_id= or page_sha256=";
        return false;
    }
    uint64_t pid = 0;
    if (!parse_u64_strict(it_pid->second, pid)) {
        err = "MERKLE_PAGE_PROOF invalid page_id";
        return false;
    }
    std::array<uint8_t, 32> cur{};
    if (!hex64_to_bytes(it_psha->second, cur)) {
        err = "MERKLE_PAGE_PROOF invalid lowercase 64-hex page_sha256";
        return false;
    }
    if (auto it_mr = kv.find("merkle_root"); it_mr != kv.end()) {
        if (!is_lower_hex64(it_mr->second) || it_mr->second != expected_root_hex) {
            fail_code = VerifyCode::TAMPER_DETECTED;
            err = "MERKLE_PAGE_PROOF merkle_root does not match CAPSULE_MERKLE_ROOT";
            return false;
        }
    }
    auto it_sib = kv.find("siblings");
    if (it_sib == kv.end() || it_sib->second.empty()) {
        fail_code = VerifyCode::TAMPER_DETECTED;
        err = "MERKLE_PAGE_PROOF missing required siblings= proof chain";
        return false;
    }
    if (it_sib->second != "none") {
        std::string_view raw = it_sib->second;
        size_t start = 0;
        while (start <= raw.size()) {
            size_t end = raw.find(',', start);
            if (end == std::string_view::npos) end = raw.size();
            std::string_view step = raw.substr(start, end - start);
            if (step.size() != 66 || (step[0] != 'L' && step[0] != 'R') || step[1] != ':') {
                err = "MERKLE_PAGE_PROOF malformed sibling entry (expected L:<64hex> or R:<64hex>)";
                return false;
            }
            std::array<uint8_t, 32> sib{};
            if (!hex64_to_bytes(step.substr(2), sib)) {
                err = "MERKLE_PAGE_PROOF invalid hex sibling";
                return false;
            }
            uint8_t pair_buf[64];
            if (step[0] == 'L') {
                std::memcpy(pair_buf, sib.data(), 32);
                std::memcpy(pair_buf + 32, cur.data(), 32);
            } else {
                std::memcpy(pair_buf, cur.data(), 32);
                std::memcpy(pair_buf + 32, sib.data(), 32);
            }
            cur = Sha256::hash_raw(pair_buf, 64);
            if (end == raw.size()) break;
            start = end + 1;
        }
    }
    if (Sha256::to_hex(cur) != expected_root_hex) {
        fail_code = VerifyCode::TAMPER_DETECTED;
        err = "MERKLE_PAGE_PROOF recomputed Merkle root mismatch";
        return false;
    }
    return true;
}

static bool is_in_set(std::string_view v, std::initializer_list<const char*> allowed) noexcept {
    for (const char* a : allowed) {
        if (v == a) return true;
    }
    return false;
}

static VerifyResult verify_certificate_bytes(std::string_view raw) {
    auto t0 = std::chrono::steady_clock::now();
    VerifyResult res;

    auto finish = [&](VerifyCode code, std::string msg) -> VerifyResult {
        auto t1 = std::chrono::steady_clock::now();
        res.code = code;
        res.error = std::move(msg);
        res.elapsed_us = std::chrono::duration<double, std::micro>(t1 - t0).count();
        return res;
    };

    if (raw.empty()) return finish(VerifyCode::VERIFY_FAILED, "empty certificate input");
    if (raw.size() > (1u << 20)) return finish(VerifyCode::VERIFY_FAILED, "certificate exceeds 1 MiB cap");

    // Reject CR (\r) and NUL (\0) bytes strictly (zero framing ambiguity)
    for (char c : raw) {
        if (c == '\r' || c == '\0') {
            return finish(VerifyCode::VERIFY_FAILED, "forbidden CR or NUL byte in certificate");
        }
    }

    // Split strictly on LF ('\n'); allow at most one single trailing newline after END_BVCERT
    std::string_view trimmed = raw;
    if (!trimmed.empty() && trimmed.back() == '\n') {
        trimmed.remove_suffix(1);
    }
    std::vector<std::string_view> lines;
    lines.reserve(20);
    size_t pos = 0;
    while (pos <= trimmed.size()) {
        size_t nl = trimmed.find('\n', pos);
        if (nl == std::string_view::npos) {
            lines.push_back(trimmed.substr(pos));
            break;
        }
        lines.push_back(trimmed.substr(pos, nl - pos));
        pos = nl + 1;
    }

    // Exact 17-line contract prevents missing, duplicate, reordered, or trailing-junk forgery!
    if (lines.size() != 17) {
        return finish(VerifyCode::VERIFY_FAILED,
                      "invalid line count: expected exactly 17 lines, got " + std::to_string(lines.size()));
    }
    if (lines[0] != "BVCERT_V1") {
        return finish(VerifyCode::VERIFY_FAILED, "line 1 must be exact literal BVCERT_V1");
    }
    if (lines[16] != "END_BVCERT") {
        return finish(VerifyCode::VERIFY_FAILED, "line 17 must be exact literal END_BVCERT");
    }

    static constexpr const char* kExpectedHeaders[15] = {
        "SCHEMA_VERSION",
        "CAPSULE_ID",
        "CAPSULE_MERKLE_ROOT",
        "SNAPSHOT_EPOCH",
        "HISTORY_ASSUMPTION",
        "OPERATION",
        "ROUTING_REGIME",
        "SOUNDNESS_LEVEL",
        "OWKD_TIER",
        "OBLIGATION_ID",
        "INPUTS_CANONICAL_JSON",
        "OUTPUT_RESULT",
        "WITNESS_TYPE",
        "WITNESS_PAYLOAD",
        "PAYLOAD_SHA256"
    };

    std::string_view vals[15];
    for (size_t i = 0; i < 15; ++i) {
        std::string_view line = lines[i + 1];
        size_t sp = line.find(' ');
        if (sp == std::string_view::npos) {
            return finish(VerifyCode::VERIFY_FAILED,
                          std::string("malformed header line (missing space) for ") + kExpectedHeaders[i]);
        }
        std::string_view key = line.substr(0, sp);
        std::string_view val = line.substr(sp + 1);
        if (key != kExpectedHeaders[i]) {
            return finish(VerifyCode::VERIFY_FAILED,
                          std::string("header order/duplicate/missing violation: expected ") +
                              kExpectedHeaders[i] + ", got " + std::string(key));
        }
        if (!is_printable_line(val)) {
            return finish(VerifyCode::VERIFY_FAILED,
                          std::string("empty or non-printable value for ") + kExpectedHeaders[i]);
        }
        vals[i] = val;
    }

    // 1. Validate PAYLOAD_SHA256 format & cryptographic digest FIRST (100% 1-bit tamper reject!)
    if (!is_lower_hex64(vals[14])) {
        return finish(VerifyCode::VERIFY_FAILED, "PAYLOAD_SHA256 is not valid 64 lowercase hex");
    }
    Sha256 hasher;
    for (size_t i = 0; i <= 14; ++i) {
        hasher.update(lines[i]);
        hasher.update("\n");
    }
    std::string computed_sha = Sha256::to_hex(hasher.digest());
    if (computed_sha != vals[14]) {
        return finish(VerifyCode::TAMPER_DETECTED,
                      "PAYLOAD_SHA256 mismatch (tamper detected): computed=" + computed_sha +
                          " claimed=" + std::string(vals[14]));
    }
    res.payload_sha256 = computed_sha;

    // 2. Strict header value checks
    if (vals[0] != "1.0") {
        return finish(VerifyCode::VERIFY_FAILED, "SCHEMA_VERSION must be 1.0");
    }
    if (!is_printable_token(vals[1])) {
        return finish(VerifyCode::VERIFY_FAILED, "CAPSULE_ID must be non-empty token without whitespace");
    }
    res.capsule_id = std::string(vals[1]);

    if (!is_lower_hex64(vals[2])) {
        return finish(VerifyCode::VERIFY_FAILED, "CAPSULE_MERKLE_ROOT must be 64 lowercase hex");
    }

    uint64_t snapshot_epoch = 0;
    if (!parse_u64_strict(vals[3], snapshot_epoch)) {
        return finish(VerifyCode::VERIFY_FAILED, "SNAPSHOT_EPOCH must be canonical uint64");
    }

    // HISTORY_ASSUMPTION: `<ZERO_PRIOR_MUTATIONS | PRIOR_EPOCH_CHAIN> <64-hex-sha256>`
    {
        size_t sp = vals[4].find(' ');
        if (sp == std::string_view::npos) {
            return finish(VerifyCode::VERIFY_FAILED, "HISTORY_ASSUMPTION missing space before hash");
        }
        std::string_view mode = vals[4].substr(0, sp);
        std::string_view hash = vals[4].substr(sp + 1);
        if (!is_in_set(mode, {"ZERO_PRIOR_MUTATIONS", "PRIOR_EPOCH_CHAIN"})) {
            return finish(VerifyCode::VERIFY_FAILED, "invalid HISTORY_ASSUMPTION mode");
        }
        if (!is_lower_hex64(hash)) {
            return finish(VerifyCode::VERIFY_FAILED, "invalid HISTORY_ASSUMPTION 64 lowercase hex hash");
        }
    }

    // Enum checks
    if (!is_in_set(vals[5], {"EVAL", "BRIEF", "IMPACT", "ASSURANCE_CHECK"})) {
        return finish(VerifyCode::VERIFY_FAILED, "invalid OPERATION enum");
    }
    res.operation = std::string(vals[5]);

    if (!is_in_set(vals[6], {"R1_PURE_GO", "R2_REVERSE_INDEX", "R3_RFP_RCU", "R5_RISK_GATED"})) {
        return finish(VerifyCode::VERIFY_FAILED, "invalid ROUTING_REGIME enum");
    }
    res.routing_regime = std::string(vals[6]);

    if (!is_in_set(vals[7], {"VERIFIED_EXACT", "VERIFIED_CONDITIONAL_NON_LOSS", "UNKNOWN_FAIL_CLOSED"})) {
        return finish(VerifyCode::VERIFY_FAILED, "invalid SOUNDNESS_LEVEL enum");
    }
    res.soundness_level = std::string(vals[7]);

    if (!is_in_set(vals[8], {"TIER_P_PUBLIC_BLACKBOX"})) {
        return finish(VerifyCode::VERIFY_FAILED, "invalid OWKD_TIER enum");
    }
    res.owkd_tier = std::string(vals[8]);

    if (!is_printable_token(vals[9])) {
        return finish(VerifyCode::VERIFY_FAILED, "OBLIGATION_ID must be non-empty token without whitespace");
    }
    res.obligation_id = std::string(vals[9]);

    // INPUTS_CANONICAL_JSON strict canonical validation
    {
        CanonicalJsonValidator jv(vals[10]);
        std::string jerr;
        if (!jv.validate(jerr)) {
            return finish(VerifyCode::VERIFY_FAILED, jerr);
        }
    }

    // WITNESS_TYPE enum
    if (!is_in_set(vals[12], {"DECISION_TABLE_ROW", "CAUSAL_FOOTPRINT_DISJOINT",
                              "MERKLE_PAGE_PROOF", "ABSTAIN_UNKNOWN"})) {
        return finish(VerifyCode::VERIFY_FAILED, "invalid WITNESS_TYPE enum");
    }
    res.witness_type = std::string(vals[12]);

    // 3. Three-Way Soundness Consistency Enforcement
    if (vals[12] == "ABSTAIN_UNKNOWN" && vals[7] != "UNKNOWN_FAIL_CLOSED") {
        return finish(VerifyCode::VERIFY_FAILED,
                      "soundness violation: ABSTAIN_UNKNOWN witness MUST have SOUNDNESS_LEVEL == UNKNOWN_FAIL_CLOSED");
    }
    if (vals[7] == "UNKNOWN_FAIL_CLOSED" && vals[12] != "ABSTAIN_UNKNOWN") {
        return finish(VerifyCode::VERIFY_FAILED,
                      "soundness violation: UNKNOWN_FAIL_CLOSED MUST pair with WITNESS_TYPE == ABSTAIN_UNKNOWN");
    }

    // 4. Parse WITNESS_PAYLOAD key=val map
    std::unordered_map<std::string, std::string> kv;
    std::string werr;
    if (!parse_kv_payload(vals[13], kv, werr)) {
        return finish(VerifyCode::VERIFY_FAILED, werr);
    }

    // 5. OWKD Tier Consistency Enforcement
    for (const char* tkey : {"owkd_tier", "tier", "cap_tier"}) {
        auto it = kv.find(tkey);
        if (it != kv.end() && it->second != vals[8]) {
            return finish(VerifyCode::VERIFY_FAILED,
                          "OWKD_TIER mismatch between header and witness payload");
        }
    }
    if (vals[8] == "TIER_P_PUBLIC_BLACKBOX") {
        if (auto it = kv.find("internal_only"); it != kv.end() && (it->second == "true" || it->second == "1")) {
            return finish(VerifyCode::VERIFY_FAILED,
                          "tier policy violation: restricted witness inside public certificate");
        }
    }

    // 6. Witness-Type Specific Mathematical Verification
    if (vals[12] == "CAUSAL_FOOTPRINT_DISJOINT") {
        if (!verify_causal_footprint_witness(kv, werr)) {
            return finish(VerifyCode::VERIFY_FAILED, werr);
        }
    } else if (vals[12] == "DECISION_TABLE_ROW") {
        auto it1 = kv.find("row_id");
        auto it2 = kv.find("matched_row");
        bool has_row = (it1 != kv.end() && !it1->second.empty()) ||
                       (it2 != kv.end() && !it2->second.empty());
        if (!has_row) {
            return finish(VerifyCode::VERIFY_FAILED,
                          "DECISION_TABLE_ROW missing non-empty row_id= or matched_row=");
        }
    } else if (vals[12] == "MERKLE_PAGE_PROOF") {
        VerifyCode fc = VerifyCode::VERIFY_FAILED;
        if (!verify_merkle_page_witness(kv, vals[2], fc, werr)) {
            return finish(fc, werr);
        }
    } else if (vals[12] == "ABSTAIN_UNKNOWN") {
        auto it1 = kv.find("reason");
        auto it2 = kv.find("code");
        bool has_reason = (it1 != kv.end() && !it1->second.empty()) ||
                          (it2 != kv.end() && !it2->second.empty());
        if (!has_reason) {
            return finish(VerifyCode::VERIFY_FAILED,
                          "ABSTAIN_UNKNOWN missing non-empty reason= or code=");
        }
    }

    return finish(VerifyCode::OK, "");
}

// ============================================================================
// Certificate Builder Helper (For Built-In `--self-test` Vectors)
// ============================================================================
static std::string build_signed_cert(
    std::string_view capsule_id,
    std::string_view merkle_root,
    uint64_t epoch,
    std::string_view history_assumption,
    std::string_view operation,
    std::string_view routing_regime,
    std::string_view soundness_level,
    std::string_view owkd_tier,
    std::string_view obligation_id,
    std::string_view inputs_json,
    std::string_view output_result,
    std::string_view witness_type,
    std::string_view witness_payload) {
    std::ostringstream os;
    os << "BVCERT_V1\n"
       << "SCHEMA_VERSION 1.0\n"
       << "CAPSULE_ID " << capsule_id << "\n"
       << "CAPSULE_MERKLE_ROOT " << merkle_root << "\n"
       << "SNAPSHOT_EPOCH " << epoch << "\n"
       << "HISTORY_ASSUMPTION " << history_assumption << "\n"
       << "OPERATION " << operation << "\n"
       << "ROUTING_REGIME " << routing_regime << "\n"
       << "SOUNDNESS_LEVEL " << soundness_level << "\n"
       << "OWKD_TIER " << owkd_tier << "\n"
       << "OBLIGATION_ID " << obligation_id << "\n"
       << "INPUTS_CANONICAL_JSON " << inputs_json << "\n"
       << "OUTPUT_RESULT " << output_result << "\n"
       << "WITNESS_TYPE " << witness_type << "\n"
       << "WITNESS_PAYLOAD " << witness_payload << "\n";
    std::string body = os.str();
    std::string digest = Sha256::hash_hex(body);
    return body + "PAYLOAD_SHA256 " + digest + "\nEND_BVCERT\n";
}

// ============================================================================
// Comprehensive Built-In `--self-test` Suite (NIST SHA-256 + Positive + >=15 Adversarial + Speed)
// ============================================================================
static int run_self_test() {
    int passed = 0;
    int failed = 0;

    auto expect = [&](bool cond, const char* name, const std::string& detail = "") {
        if (cond) {
            ++passed;
        } else {
            ++failed;
            std::fprintf(stderr, "SELF-TEST FAIL: %s%s%s\n",
                         name, detail.empty() ? "" : " -> ", detail.c_str());
        }
    };

    // --- Part A: NIST FIPS-180-4 SHA-256 Official Test Vectors ---
    expect(Sha256::hash_hex("") ==
               "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
           "FIPS-180-4 SHA256 empty string");
    expect(Sha256::hash_hex("abc") ==
               "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
           "FIPS-180-4 SHA256 'abc'");
    expect(Sha256::hash_hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") ==
               "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1",
           "FIPS-180-4 SHA256 448-bit message");
    {
        std::string million_a(1000000, 'a');
        expect(Sha256::hash_hex(million_a) ==
                   "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0",
               "FIPS-180-4 SHA256 1M 'a'");
    }

    const std::string kZeroHash(64, '0');
    const std::string kRoot = Sha256::hash_hex("capsule_root_v2_test");
    const std::string kHist = "ZERO_PRIOR_MUTATIONS " + Sha256::hash_hex("zero_mutations");

    // --- Part B: Positive Certificates Across ALL 5 Witness Types ---
    std::string cert_dt = build_signed_cert(
        "cap_demo_01", kRoot, 42, kHist,
        "EVAL", "R1_PURE_GO", "VERIFIED_EXACT", "TIER_P_PUBLIC_BLACKBOX",
        "policy_budget_gate", "{\"budget_mib\":256,\"peak_mib\":128}",
        "APPROVE_LEDGER_COMPLIANT", "DECISION_TABLE_ROW",
        "row_id=DEFAULT owkd_tier=TIER_P_PUBLIC_BLACKBOX");
    {
        auto r = verify_certificate_bytes(cert_dt);
        expect(r.code == VerifyCode::OK, "Positive DECISION_TABLE_ROW cert", r.error);
    }

    std::string cert_cf = build_signed_cert(
        "cap_demo_01", kRoot, 43, "PRIOR_EPOCH_CHAIN " + Sha256::hash_hex("ep42"),
        "ASSURANCE_CHECK", "R2_REVERSE_INDEX", "VERIFIED_CONDITIONAL_NON_LOSS", "TIER_P_PUBLIC_BLACKBOX",
        "ob_selective_007", "{\"delta_count\":3}",
        "RETAIN_VALID", "CAUSAL_FOOTPRINT_DISJOINT",
        "supp=2,7,19,44 delta=1,5,18,45 disjoint=true owkd_tier=TIER_P_PUBLIC_BLACKBOX");
    {
        auto r = verify_certificate_bytes(cert_cf);
        expect(r.code == VerifyCode::OK, "Positive CAUSAL_FOOTPRINT_DISJOINT cert", r.error);
    }

    // Merkle page proof with real 2-level binary SHA-256 Merkle chain!
    {
        auto leaf0 = Sha256::hash_raw(reinterpret_cast<const uint8_t*>("page0_bytes"), 11);
        auto leaf1 = Sha256::hash_raw(reinterpret_cast<const uint8_t*>("page1_bytes"), 11);
        auto leaf2 = Sha256::hash_raw(reinterpret_cast<const uint8_t*>("page2_bytes"), 11);
        auto leaf3 = Sha256::hash_raw(reinterpret_cast<const uint8_t*>("page3_bytes"), 11);
        uint8_t pair[64];
        std::memcpy(pair, leaf0.data(), 32);
        std::memcpy(pair + 32, leaf1.data(), 32);
        auto h01 = Sha256::hash_raw(pair, 64);
        std::memcpy(pair, leaf2.data(), 32);
        std::memcpy(pair + 32, leaf3.data(), 32);
        auto h23 = Sha256::hash_raw(pair, 64);
        std::memcpy(pair, h01.data(), 32);
        std::memcpy(pair + 32, h23.data(), 32);
        auto mroot = Sha256::to_hex(Sha256::hash_raw(pair, 64));

        std::string wp = "page_id=1 page_sha256=" + Sha256::to_hex(leaf1) +
                         " merkle_root=" + mroot +
                         " siblings=L:" + Sha256::to_hex(leaf0) + ",R:" + Sha256::to_hex(h23);
        std::string cert_mk = build_signed_cert(
            "cap_paged_02", mroot, 7, kHist,
            "BRIEF", "R5_RISK_GATED", "VERIFIED_EXACT", "TIER_P_PUBLIC_BLACKBOX",
            "page_integrity_1", "{\"page\":1}",
            "PAGE_AUTHENTICATED", "MERKLE_PAGE_PROOF", wp);
        auto r = verify_certificate_bytes(cert_mk);
        expect(r.code == VerifyCode::OK, "Positive MERKLE_PAGE_PROOF with 2-level sibling chain", r.error);
    }

    std::string cert_abstain = build_signed_cert(
        "cap_demo_01", kRoot, 44, kHist,
        "ASSURANCE_CHECK", "R3_RFP_RCU", "UNKNOWN_FAIL_CLOSED", "TIER_P_PUBLIC_BLACKBOX",
        "ob_uncovered_99", "{\"query\":\"custom_pred\"}",
        "UNKNOWN", "ABSTAIN_UNKNOWN",
        "reason=OUT_OF_FORMAL_COVERAGE");
    {
        auto r = verify_certificate_bytes(cert_abstain);
        expect(r.code == VerifyCode::OK, "Positive ABSTAIN_UNKNOWN fail-closed cert", r.error);
    }

    // --- Part C: >= 15 Adversarial Tamper & Forgery Rejection Tests ---

    // ADV-1..ADV-3: 1-bit flips across header, body, and digest
    {
        std::string t1 = cert_dt;
        t1[20] ^= 0x01; // flip 1 bit in header
        auto r = verify_certificate_bytes(t1);
        expect(r.code != VerifyCode::OK, "ADV-1: 1-bit flip in header rejected");
    }
    {
        std::string t2 = cert_dt;
        size_t idx = t2.find("WITNESS_PAYLOAD ");
        if (idx != std::string::npos && idx + 20 < t2.size()) {
            t2[idx + 20] = (t2[idx + 20] == 'X') ? 'Y' : 'X';
        }
        auto r = verify_certificate_bytes(t2);
        expect(r.code == VerifyCode::TAMPER_DETECTED, "ADV-2: 1-bit payload tamper rejected (exit 40)");
    }
    {
        std::string t3 = cert_dt;
        size_t idx = t3.find("PAYLOAD_SHA256 ") + 15;
        t3[idx] = (t3[idx] == 'a') ? 'b' : 'a';
        auto r = verify_certificate_bytes(t3);
        expect(r.code == VerifyCode::TAMPER_DETECTED, "ADV-3: PAYLOAD_SHA256 bit flip rejected (exit 40)");
    }

    // ADV-4: Missing HISTORY_ASSUMPTION header
    {
        std::string bad = cert_dt;
        size_t p1 = bad.find("HISTORY_ASSUMPTION ");
        size_t p2 = bad.find('\n', p1);
        bad.erase(p1, p2 - p1 + 1);
        auto r = verify_certificate_bytes(bad);
        expect(r.code == VerifyCode::VERIFY_FAILED, "ADV-4: missing HISTORY_ASSUMPTION rejected");
    }

    // ADV-5: Duplicate HISTORY_ASSUMPTION header
    {
        std::string bad = cert_dt;
        size_t p1 = bad.find("HISTORY_ASSUMPTION ");
        size_t p2 = bad.find('\n', p1);
        std::string hline = bad.substr(p1, p2 - p1 + 1);
        bad.insert(p2 + 1, hline);
        auto r = verify_certificate_bytes(bad);
        expect(r.code == VerifyCode::VERIFY_FAILED, "ADV-5: duplicate HISTORY_ASSUMPTION rejected");
    }

    // ADV-9: Unsorted CAUSAL_FOOTPRINT_DISJOINT (classic [3,1] vs [2,1] counterexample!)
    {
        std::string forged = build_signed_cert(
            "cap_demo_01", kRoot, 45, kHist,
            "ASSURANCE_CHECK", "R2_REVERSE_INDEX", "VERIFIED_CONDITIONAL_NON_LOSS", "TIER_P_PUBLIC_BLACKBOX",
            "ob_unsorted", "{}", "RETAIN_VALID", "CAUSAL_FOOTPRINT_DISJOINT",
            "supp=3,1 delta=2,1 disjoint=true");
        auto r = verify_certificate_bytes(forged);
        expect(r.code == VerifyCode::VERIFY_FAILED, "ADV-9: unsorted CAUSAL_FOOTPRINT_DISJOINT rejected");
    }

    // ADV-10: Overlapping sorted CAUSAL_FOOTPRINT_DISJOINT (share 7!)
    {
        std::string forged = build_signed_cert(
            "cap_demo_01", kRoot, 45, kHist,
            "ASSURANCE_CHECK", "R2_REVERSE_INDEX", "VERIFIED_CONDITIONAL_NON_LOSS", "TIER_P_PUBLIC_BLACKBOX",
            "ob_overlap", "{}", "RETAIN_VALID", "CAUSAL_FOOTPRINT_DISJOINT",
            "supp=1,7,9 delta=2,7,10 disjoint=true");
        auto r = verify_certificate_bytes(forged);
        expect(r.code == VerifyCode::VERIFY_FAILED, "ADV-10: intersecting CAUSAL_FOOTPRINT_DISJOINT rejected");
    }

    // ADV-11: ABSTAIN_UNKNOWN masquerading as VERIFIED_EXACT
    {
        std::string forged = build_signed_cert(
            "cap_demo_01", kRoot, 46, kHist,
            "ASSURANCE_CHECK", "R3_RFP_RCU", "VERIFIED_EXACT", "TIER_P_PUBLIC_BLACKBOX",
            "ob_masquerade", "{}", "APPROVE", "ABSTAIN_UNKNOWN",
            "reason=OUT_OF_FORMAL_COVERAGE");
        auto r = verify_certificate_bytes(forged);
        expect(r.code == VerifyCode::VERIFY_FAILED, "ADV-11: ABSTAIN_UNKNOWN as VERIFIED_EXACT rejected");
    }

    // ADV-12: Tier consistency mismatch (witness tier disagrees with header tier)
    {
        std::string forged = build_signed_cert(
            "cap_demo_01", kRoot, 47, kHist,
            "EVAL", "R3_RFP_RCU", "VERIFIED_EXACT", "TIER_P_PUBLIC_BLACKBOX",
            "ob_tier_mismatch", "{}", "DENIED_OUT", "DECISION_TABLE_ROW",
            "row_id=R_RESTRICTED owkd_tier=TIER_RESTRICTED_OTHER");
        auto r = verify_certificate_bytes(forged);
        expect(r.code == VerifyCode::VERIFY_FAILED, "ADV-12: tier mismatch rejected");
    }

    // ADV-13: Trailing junk after END_BVCERT
    {
        std::string junk = cert_dt + "EXTRA_FORGED_LINE 1\n";
        auto r = verify_certificate_bytes(junk);
        expect(r.code == VerifyCode::VERIFY_FAILED, "ADV-13: trailing junk after END_BVCERT rejected");
    }

    // ADV-14: Unsorted keys in INPUTS_CANONICAL_JSON
    {
        std::string forged = build_signed_cert(
            "cap_demo_01", kRoot, 48, kHist,
            "EVAL", "R1_PURE_GO", "VERIFIED_EXACT", "TIER_P_PUBLIC_BLACKBOX",
            "ob_unsorted_json", "{\"z\":1,\"a\":2}", "OK", "DECISION_TABLE_ROW",
            "row_id=R1");
        auto r = verify_certificate_bytes(forged);
        expect(r.code == VerifyCode::VERIFY_FAILED, "ADV-14: unsorted JSON keys rejected");
    }

    // ADV-15: Uppercase hex in CAPSULE_MERKLE_ROOT
    {
        std::string upper_root = kRoot;
        for (char& c : upper_root) {
            if (c >= 'a' && c <= 'f') c = static_cast<char>(c - 'a' + 'A');
        }
        std::string forged = build_signed_cert(
            "cap_demo_01", upper_root, 49, kHist,
            "EVAL", "R1_PURE_GO", "VERIFIED_EXACT", "TIER_P_PUBLIC_BLACKBOX",
            "ob_upper_hex", "{}", "OK", "DECISION_TABLE_ROW",
            "row_id=R1");
        auto r = verify_certificate_bytes(forged);
        expect(r.code == VerifyCode::VERIFY_FAILED, "ADV-15: uppercase hex merkle root rejected");
    }

    // ADV-16: Tampered MERKLE_PAGE_PROOF sibling chain (resigned cert, bad Merkle proof!)
    {
        std::string bad_leaf = Sha256::hash_hex("tampered_page");
        std::string wp = "page_id=0 page_sha256=" + bad_leaf +
                         " siblings=R:" + Sha256::hash_hex("sib");
        std::string forged = build_signed_cert(
            "cap_paged_02", kRoot, 7, kHist,
            "BRIEF", "R5_RISK_GATED", "VERIFIED_EXACT", "TIER_P_PUBLIC_BLACKBOX",
            "page_integrity_0", "{\"page\":0}",
            "PAGE_AUTHENTICATED", "MERKLE_PAGE_PROOF", wp);
        auto r = verify_certificate_bytes(forged);
        expect(r.code == VerifyCode::TAMPER_DETECTED, "ADV-16: forged Merkle page proof rejected (exit 40)");
    }

    // ADV-17 (#28): Forged MERKLE_PAGE_PROOF with siblings=none and bogus page_sha256=0000...0000
    {
        std::string wp = "page_id=999 page_sha256=" + kZeroHash + " siblings=none";
        std::string forged = build_signed_cert(
            "cap_paged_02", kRoot, 7, kHist,
            "BRIEF", "R5_RISK_GATED", "VERIFIED_EXACT", "TIER_P_PUBLIC_BLACKBOX",
            "page_integrity_999", "{\"page\":999}",
            "PAGE_AUTHENTICATED", "MERKLE_PAGE_PROOF", wp);
        auto r = verify_certificate_bytes(forged);
        expect(r.code == VerifyCode::TAMPER_DETECTED,
               "ADV-17: MERKLE_PAGE_PROOF siblings=none with bogus page_sha256 rejected (exit 40)");
    }

    // ADV-18 (#29): Forged MERKLE_PAGE_PROOF omitting required siblings= key entirely
    {
        std::string wp = "page_id=999 page_sha256=" + kZeroHash;
        std::string forged = build_signed_cert(
            "cap_paged_02", kRoot, 7, kHist,
            "BRIEF", "R5_RISK_GATED", "VERIFIED_EXACT", "TIER_P_PUBLIC_BLACKBOX",
            "page_integrity_nosib", "{\"page\":999}",
            "PAGE_AUTHENTICATED", "MERKLE_PAGE_PROOF", wp);
        auto r = verify_certificate_bytes(forged);
        expect(r.code == VerifyCode::TAMPER_DETECTED,
               "ADV-18: MERKLE_PAGE_PROOF missing siblings= key rejected (exit 40)");
    }

    // --- Part D: 1,000-Certificate Throughput & < 1 ms Latency Verification ---
    const int kBenchN = 1000;
    auto bt0 = std::chrono::steady_clock::now();
    for (int i = 0; i < kBenchN; ++i) {
        const std::string& sample = (i % 3 == 0) ? cert_dt : ((i % 3 == 1) ? cert_cf : cert_abstain);
        auto r = verify_certificate_bytes(sample);
        if (r.code != VerifyCode::OK) {
            ++failed;
            break;
        }
    }
    auto bt1 = std::chrono::steady_clock::now();
    double total_ms = std::chrono::duration<double, std::milli>(bt1 - bt0).count();
    double mean_ms = total_ms / static_cast<double>(kBenchN);
    expect(mean_ms < 1.0, "Latency gate < 1.0 ms/cert");

    std::printf("bv-cert-verify --self-test: %d passed, %d failed (1000-cert mean=%.4f ms/cert, total=%.2f ms)\n",
                passed, failed, mean_ms, total_ms);
    return (failed == 0) ? 0 : 1;
}

static bool read_all_file(const std::string& path, std::string& out) {
    if (path == "-") {
        std::ostringstream ss;
        ss << std::cin.rdbuf();
        out = ss.str();
        return true;
    }
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs) return false;
    std::ostringstream ss;
    ss << ifs.rdbuf();
    out = ss.str();
    return true;
}

static std::string json_escape(std::string_view s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (char c : s) {
        if (c == '"') out += "\\\"";
        else if (c == '\\') out += "\\\\";
        else if (c == '\n') out += "\\n";
        else out.push_back(c);
    }
    return out;
}

} // namespace bvcert

int main(int argc, char** argv) {
    bool json_mode = false;
    bool quiet = false;
    std::vector<std::string> files;

    for (int i = 1; i < argc; ++i) {
        std::string_view arg(argv[i]);
        if (arg == "--self-test") {
            return bvcert::run_self_test();
        } else if (arg == "--json") {
            json_mode = true;
        } else if (arg == "--quiet" || arg == "-q") {
            quiet = true;
        } else if (arg == "--help" || arg == "-h") {
            std::printf("Usage: bv-cert-verify [--self-test] [--json] [--quiet] <cert.bvcert | -> ...\n");
            return 0;
        } else {
            files.emplace_back(arg);
        }
    }

    if (files.empty()) {
        std::fprintf(stderr, "Usage: bv-cert-verify [--self-test] [--json] [--quiet] <cert.bvcert | -> ...\n");
        return 2;
    }

    int worst_exit = 0;
    for (const auto& f : files) {
        std::string data;
        if (!bvcert::read_all_file(f, data)) {
            if (!quiet) std::fprintf(stderr, "ERROR: cannot read '%s'\n", f.c_str());
            return 2;
        }
        auto res = bvcert::verify_certificate_bytes(data);
        int code = static_cast<int>(res.code);
        if (code != 0) {
            if (worst_exit == 0 || code == 40) worst_exit = code;
        }
        if (json_mode) {
            std::printf("{\"file\":\"%s\",\"status\":\"%s\",\"exit_code\":%d,"
                        "\"capsule_id\":\"%s\",\"obligation_id\":\"%s\","
                        "\"soundness_level\":\"%s\",\"owkd_tier\":\"%s\","
                        "\"witness_type\":\"%s\",\"payload_sha256\":\"%s\","
                        "\"elapsed_us\":%.2f,\"error\":\"%s\"}\n",
                        bvcert::json_escape(f).c_str(),
                        (code == 0 ? "PASS" : (code == 40 ? "TAMPER_DETECTED" : "FAIL")),
                        code,
                        bvcert::json_escape(res.capsule_id).c_str(),
                        bvcert::json_escape(res.obligation_id).c_str(),
                        bvcert::json_escape(res.soundness_level).c_str(),
                        bvcert::json_escape(res.owkd_tier).c_str(),
                        bvcert::json_escape(res.witness_type).c_str(),
                        res.payload_sha256.c_str(),
                        res.elapsed_us,
                        bvcert::json_escape(res.error).c_str());
        } else if (!quiet) {
            if (code == 0) {
                std::printf("PASS %s [soundness=%s witness=%s tier=%s %.2f us]\n",
                            f.c_str(), res.soundness_level.c_str(),
                            res.witness_type.c_str(), res.owkd_tier.c_str(), res.elapsed_us);
            } else {
                std::fprintf(stderr, "FAIL(%d) %s: %s\n", code, f.c_str(), res.error.c_str());
            }
        }
    }
    return worst_exit;
}
