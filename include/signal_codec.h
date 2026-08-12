// signal_codec.h
// Declarative layer on top of BitWriter/BitReader, similar to how CAN
// signals are defined in a DBC file: start bit, length, signedness, and
// a scale/offset to convert raw <-> physical value.
//
//   physical_value = raw_value * scale + offset
//   raw_value      = (physical_value - offset) / scale     (rounded)

#pragma once

#include "bit_reader.h"
#include "bit_writer.h"

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

struct SignalSpec {
    std::string name;
    unsigned bit_length;   // 1-64
    bool is_signed;
    double scale;          // physical units per raw LSB
    double offset;         // physical value when raw == 0
};

// Signals are written in the order you call this; caller controls layout.
inline void encodeSignal(BitWriter& writer, const SignalSpec& spec, double physicalValue) {
    double rawDouble = (physicalValue - spec.offset) / spec.scale;
    std::int64_t raw = static_cast<std::int64_t>(std::llround(rawDouble));

    if (spec.is_signed) {
        writer.writeSigned(raw, spec.bit_length);
    } else {
        writer.writeBits(static_cast<std::uint64_t>(raw), spec.bit_length);
    }
}

inline double decodeSignal(BitReader& reader, const SignalSpec& spec) {
    std::int64_t raw = spec.is_signed
        ? reader.readSigned(spec.bit_length)
        : static_cast<std::int64_t>(reader.readBits(spec.bit_length));
    return static_cast<double>(raw) * spec.scale + spec.offset;
}

// Encodes an ordered set of (spec, value) pairs into one buffer.
inline std::vector<std::uint8_t> encodeFrame(
    const std::vector<SignalSpec>& specs,
    const std::vector<double>& values) {
    std::vector<std::uint8_t> buffer;
    BitWriter writer(buffer);
    for (std::size_t i = 0; i < specs.size(); ++i) {
        encodeSignal(writer, specs[i], values[i]);
    }
    return buffer;
}

inline std::vector<double> decodeFrame(
    const std::vector<SignalSpec>& specs,
    const std::vector<std::uint8_t>& buffer) {
    BitReader reader(buffer);
    std::vector<double> values;
    values.reserve(specs.size());
    for (const auto& spec : specs) {
        values.push_back(decodeSignal(reader, spec));
    }
    return values;
}

