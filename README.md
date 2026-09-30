# Bit-Level Protocol Codec

A small C++17 library for packing and unpacking arbitrary bit-width fields
into byte buffers - the same kind of bit-packing that real CAN and UDS
messages rely on, where a 12-bit signal might start at bit 3 of one byte
and finish partway into the next.

Built as a standalone, independently-tested module so it can be dropped
into the [automotive-ecu-simulator](https://github.com/HusejnG/automotive-ecu-simulator)
project as the frame encode/decode layer for CAN and UDS messages, instead
of hand-rolling shift-and-mask logic separately for every message type.

## Why this exists

Hand-writing `(value >> 3) & 0x1F`-style bit manipulation for every CAN
signal gets error-prone fast, especially once a field crosses a byte
boundary or needs sign extension. Real tooling (DBC files, AUTOSAR
signal definitions) describes each signal declaratively - start bit,
length, signedness, and a scale/offset to convert between the raw
transmitted value and a physical unit (volts, amps, degrees C) - and a
codec applies that description mechanically. This library is a minimal
version of that layer (without start-bit positions; see below).

## Two levels of API

**Low level - `BitWriter` / `BitReader`:** pack/unpack raw integers of any
bit width (1–64 bits), MSB-first, with correct handling of fields that
straddle byte boundaries and two's-complement sign extension.

```cpp
std::vector<std::uint8_t> buffer;
BitWriter writer(buffer);
writer.writeBits(0x5, 3);       // 3-bit field
writer.writeSigned(-42, 12);    // 12-bit signed field, two's complement

BitReader reader(buffer);
auto a = reader.readBits(3);       // 0x5
auto b = reader.readSigned(12);    // -42
```

**High level — `SignalSpec` / `encodeSignal` / `decodeSignal`:** declare a
signal with the same properties a DBC file uses (bit length,
signed/unsigned, scale, offset) and encode/decode physical values
directly. Unlike a DBC file there's no start bit: signals are packed
MSB-first, one after another, in the order they're written. Values
outside a signal's range are saturated to the nearest end of the range
rather than silently wrapping around (999 V in a 16-bit, 0.01 V signal
becomes 655.35 V, not 343.64 V).

```cpp
SignalSpec temperature{"temperature_c", 8, /*signed=*/false,
                        /*scale=*/1.0, /*offset=*/-40.0};
// raw 0-255 maps to -40..215 C, the standard automotive temperature encoding

encodeSignal(writer, temperature, 31.0);   // packs the raw byte
double back = decodeSignal(reader, temperature); // 31.0
```

## Example: packing a BMS status frame

[`examples/bms_frame_example.cpp`](examples/bms_frame_example.cpp) packs a
Battery Management System status update into a 6-byte payload - the exact
signal set (pack voltage, pack current, state of charge, temperature) that
the BMS ECU node in the ECU simulator project needs to put on the bus:

```
Encoded CAN frame (6 bytes): 8e 80 01 c2 7d 47

Decoded signals:
  pack_voltage_v = 364.8
  pack_current_a = 45
  state_of_charge = 62.5
  temperature_c = 31
```

Round trip is exact within each signal's resolution (e.g. 0.01V steps for
voltage) — verified by the test suite, not just this one example.

## Building

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release -j
```

Works identically on Linux, macOS, and Windows (MSVC or MinGW) - no
platform-specific code anywhere in the library.

Run the example:
```bash
./build/bms_frame_example              # Linux / macOS
build\Release\bms_frame_example.exe    # Windows (MSVC / Visual Studio)
```

Run the tests:
```bash
cd build
ctest --output-on-failure          # Linux / macOS
ctest --output-on-failure -C Release   # Windows (MSVC / Visual Studio)
```

## Test coverage

- Round-trip correctness across bit widths from 1 to 64 bits
- Fields that deliberately straddle byte boundaries
- Signed round trips including the min/max representable values for a
  given bit width
- Byte-alignment padding
- Full multi-signal frame round trip (the BMS example, exercised as a test
  rather than just a demo)
- Saturation of out-of-range physical values, signed and unsigned

## Possible extensions

- Explicit start-bit positions, so a frame layout can be copied straight
  from a DBC file instead of relying on write order
- Little-endian ("Intel") bit ordering, to match DBC files that use it
  instead of the Motorola/MSB-first convention implemented here
- A `.dbc`-like text format that generates `SignalSpec` tables at build
  time instead of writing them by hand

Already done: [automotive-ecu-simulator](https://github.com/HusejnG/automotive-ecu-simulator)
uses this library (pulled in with CMake `FetchContent`) to encode its BMS
status frames and UDS data values.
