// signal_codec.h
// Declarative layer on top of BitWriter/BitReader, loosely modelled on how
// CAN signals are defined in a DBC file: length, signedness, and a
// scale/offset to convert raw <-> physical value. Unlike a DBC file there
// is no start bit: signals are packed MSB-first, one after another, in the
// order they are written.
//
//   physical_value = raw_value * scale + offset
//   raw_value      = (physical_value - offset) / scale     (rounded)
//
// A physical value outside what the signal can represent is saturated to
// the nearest end of the range instead of silently wrapping around.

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

// Clamps a raw value to what fits in the signal's bit width. Up to 52 bits
// every integer in the range is exactly representable as a double; wider
// signals are left to the caller.
inline double saturateRaw(const SignalSpec& spec, double raw) {
    if (spec.bit_length > 52) {
        return raw;
    }
    const double span = std::ldexp(1.0, static_cast<int>(spec.bit_length));
    const double lo = spec.is_signed ? -span / 2.0 : 0.0;
    const double hi = spec.is_signed ? span / 2.0 - 1.0 : span - 1.0;
    return raw < lo ? lo : (raw > hi ? hi : raw);
}

// Signals are written in the order you call this; caller controls layout.
inline void encodeSignal(BitWriter& writer, const SignalSpec& spec, double physicalValue) {
    double rawDouble = saturateRaw(spec, (physicalValue - spec.offset) / spec.scale);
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

