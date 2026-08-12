// bit_writer.h
// Packs values of arbitrary bit width (1-64 bits) into a byte buffer,
// MSB-first across byte boundaries (Motorola-style bit numbering, same
// as most CAN DBC signal definitions).

#pragma once

#include <cstdint>
#include <vector>

class BitWriter {
public:
    explicit BitWriter(std::vector<std::uint8_t>& buffer) : buffer_(buffer) {}

    // Writes the low bitCount bits of value, MSB-first. bitCount in [1, 64].
    void writeBits(std::uint64_t value, unsigned bitCount) {
        for (unsigned i = 0; i < bitCount; ++i) {
            unsigned bitFromMsb = bitCount - 1 - i;
            bool bit = ((value >> bitFromMsb) & 0x1U) != 0;

            std::size_t byteIndex = bitPos_ / 8;
            unsigned bitInByte = 7 - static_cast<unsigned>(bitPos_ % 8);

            if (byteIndex >= buffer_.size()) {
                buffer_.resize(byteIndex + 1, 0);
            }
            if (bit) {
                buffer_[byteIndex] |= static_cast<std::uint8_t>(1U << bitInByte);
            }
            ++bitPos_;
        }
    }

    // Two's-complement signed write, bitCount wide.
    void writeSigned(std::int64_t value, unsigned bitCount) {
        std::uint64_t mask = (bitCount >= 64) ? ~0ULL : ((1ULL << bitCount) - 1);
        writeBits(static_cast<std::uint64_t>(value) & mask, bitCount);
    }

    // Zero-pads to the next byte boundary.
    void alignToByte() {
        unsigned remainder = static_cast<unsigned>(bitPos_ % 8);
        if (remainder != 0) {
            writeBits(0, 8 - remainder);
        }
    }

    std::size_t bitPosition() const { return bitPos_; }

private:
    std::vector<std::uint8_t>& buffer_;
    std::size_t bitPos_ = 0;
};

