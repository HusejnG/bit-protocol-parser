// bit_reader.h
// Reads values of arbitrary bit width (1-64 bits) back out of a byte
// buffer, matching BitWriter's MSB-first layout. Reading past the end of
// the buffer just returns 0 bits instead of throwing.

#pragma once

#include <cstdint>
#include <vector>

class BitReader {
public:
    explicit BitReader(const std::vector<std::uint8_t>& buffer) : buffer_(buffer) {}

    std::uint64_t readBits(unsigned bitCount) {
        std::uint64_t value = 0;
        for (unsigned i = 0; i < bitCount; ++i) {
            std::size_t byteIndex = bitPos_ / 8;
            unsigned bitInByte = 7 - static_cast<unsigned>(bitPos_ % 8);

            bool bit = false;
            if (byteIndex < buffer_.size()) {
                bit = ((buffer_[byteIndex] >> bitInByte) & 0x1U) != 0;
            }
            value = (value << 1) | (bit ? 1U : 0U);
            ++bitPos_;
        }
        return value;
    }

    // Sign-extends the result, e.g. 12 bits of 0xFFF comes back as -1.
    std::int64_t readSigned(unsigned bitCount) {
        std::uint64_t raw = readBits(bitCount);
        if (bitCount == 0 || bitCount >= 64) {
            return static_cast<std::int64_t>(raw);
        }
        std::uint64_t signBit = 1ULL << (bitCount - 1);
        if (raw & signBit) {
            std::uint64_t extended = raw | (~0ULL << bitCount);
            return static_cast<std::int64_t>(extended);
        }
        return static_cast<std::int64_t>(raw);
    }

    void alignToByte() {
        unsigned remainder = static_cast<unsigned>(bitPos_ % 8);
        if (remainder != 0) {
            readBits(8 - remainder);
        }
    }

    std::size_t bitPosition() const { return bitPos_; }

private:
    const std::vector<std::uint8_t>& buffer_;
    std::size_t bitPos_ = 0;
};

