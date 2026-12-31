#pragma once

#include <array>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace arke {

struct ZipEntry {
  std::string name;
  std::vector<uint8_t> data;
};

inline uint32_t crc32(const uint8_t* data, size_t len) {
  static const auto table = []() {
    std::array<uint32_t, 256> t{};
    for (uint32_t i = 0; i < 256; ++i) {
      uint32_t c = i;
      for (int k = 0; k < 8; ++k) c = (c & 1) ? (0xEDB88320U ^ (c >> 1)) : (c >> 1);
      t[i] = c;
    }
    return t;
  }();
  uint32_t crc = 0xFFFFFFFFU;
  for (size_t i = 0; i < len; ++i) crc = table[(crc ^ data[i]) & 0xFF] ^ (crc >> 8);
  return crc ^ 0xFFFFFFFFU;
}

inline void writeU16(std::vector<uint8_t>& out, uint16_t v) {
  out.push_back(static_cast<uint8_t>(v & 0xFF));
  out.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
}

inline void writeU32(std::vector<uint8_t>& out, uint32_t v) {
  out.push_back(static_cast<uint8_t>(v & 0xFF));
  out.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
  out.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
  out.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
}

inline uint16_t readU16(const uint8_t* p) {
  return static_cast<uint16_t>(p[0] | (static_cast<uint16_t>(p[1]) << 8));
}

inline uint32_t readU32(const uint8_t* p) {
  return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
         (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
}

// Pure C++20 RFC 1951 DEFLATE decompressor (supports uncompressed, fixed Huffman, dynamic Huffman)
namespace detail {

struct BitReader {
  const uint8_t* data;
  size_t size;
  size_t bytePos = 0;
  uint32_t bitBuf = 0;
  int bitCount = 0;

  void alignByte() {
    bitBuf = 0;
    bitCount = 0;
  }

  uint32_t readBits(int n) {
    while (bitCount < n) {
      if (bytePos >= size) throw std::runtime_error("Unexpected EOF in DEFLATE stream");
      bitBuf |= static_cast<uint32_t>(data[bytePos++]) << bitCount;
      bitCount += 8;
    }
    uint32_t val = bitBuf & ((1U << n) - 1U);
    bitBuf >>= n;
    bitCount -= n;
    return val;
  }

  uint16_t readAlignedU16() {
    alignByte();
    if (bytePos + 2 > size) throw std::runtime_error("Unexpected EOF in stored block");
    uint16_t v = readU16(data + bytePos);
    bytePos += 2;
    return v;
  }
};

struct HuffTree {
  static constexpr int MAX_BITS = 15;
  std::array<int, MAX_BITS + 1> count{};
  std::vector<int> symbols;

  void build(const std::vector<int>& lengths) {
    count.fill(0);
    for (int len : lengths) {
      if (len > 0 && len <= MAX_BITS) count[len]++;
    }
    std::array<int, MAX_BITS + 1> offs{};
    int total = 0;
    for (int b = 1; b <= MAX_BITS; ++b) {
      offs[b] = total;
      total += count[b];
    }
    symbols.assign(static_cast<size_t>(total), 0);
    for (size_t sym = 0; sym < lengths.size(); ++sym) {
      int len = lengths[sym];
      if (len > 0) symbols[static_cast<size_t>(offs[len]++)] = static_cast<int>(sym);
    }
  }

  int decode(BitReader& br) const {
    int code = 0;
    int first = 0;
    int index = 0;
    for (int len = 1; len <= MAX_BITS; ++len) {
      code |= static_cast<int>(br.readBits(1));
      int c = count[len];
      if (code - c < first) {
        return symbols[static_cast<size_t>(index + (code - first))];
      }
      index += c;
      first += c;
      first <<= 1;
      code <<= 1;
    }
    throw std::runtime_error("Invalid Huffman code");
  }
};

inline std::vector<uint8_t> inflateRaw(const uint8_t* src, size_t len) {
  BitReader br{src, len};
  std::vector<uint8_t> out;

  static const int lenBase[29] = {3,  4,  5,  6,  7,  8,  9,  10, 11, 13, 15, 17, 19, 23, 27,
                                  31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
  static const int lenExtra[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
                                   2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
  static const int distBase[30] = {1,    2,    3,    4,    5,    7,    9,    13,   17,   25,
                                   33,   49,   65,   97,   129,  193,  257,  385,  513,  769,
                                   1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
  static const int distExtra[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6,
                                    6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
  static const int clOrder[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};

  bool bfinal = false;
  while (!bfinal) {
    bfinal = br.readBits(1) != 0;
    uint32_t btype = br.readBits(2);
    if (btype == 0) {
      uint16_t blen = br.readAlignedU16();
      uint16_t nlen = br.readAlignedU16();
      if (static_cast<uint16_t>(blen ^ 0xFFFFU) != nlen) throw std::runtime_error("Corrupt stored block");
      if (br.bytePos + blen > br.size) throw std::runtime_error("Stored block overflow");
      out.insert(out.end(), br.data + br.bytePos, br.data + br.bytePos + blen);
      br.bytePos += blen;
    } else if (btype == 1 || btype == 2) {
      HuffTree litTree, distTree;
      if (btype == 1) {
        std::vector<int> ll(288), dl(32, 5);
        for (int i = 0; i <= 143; ++i) ll[i] = 8;
        for (int i = 144; i <= 255; ++i) ll[i] = 9;
        for (int i = 256; i <= 279; ++i) ll[i] = 7;
        for (int i = 280; i <= 287; ++i) ll[i] = 8;
        litTree.build(ll);
        distTree.build(dl);
      } else {
        int hlit = static_cast<int>(br.readBits(5)) + 257;
        int hdist = static_cast<int>(br.readBits(5)) + 1;
        int hclen = static_cast<int>(br.readBits(4)) + 4;
        std::vector<int> clLens(19, 0);
        for (int i = 0; i < hclen; ++i) clLens[clOrder[i]] = static_cast<int>(br.readBits(3));
        HuffTree clTree;
        clTree.build(clLens);
        std::vector<int> allLens(static_cast<size_t>(hlit + hdist), 0);
        int idx = 0;
        while (idx < hlit + hdist) {
          int sym = clTree.decode(br);
          if (sym < 16) {
            allLens[static_cast<size_t>(idx++)] = sym;
          } else {
            int rep = 0, val = 0;
            if (sym == 16) {
              if (idx == 0) throw std::runtime_error("Bad rep 16");
              val = allLens[static_cast<size_t>(idx - 1)];
              rep = 3 + static_cast<int>(br.readBits(2));
            } else if (sym == 17) {
              rep = 3 + static_cast<int>(br.readBits(3));
            } else {
              rep = 11 + static_cast<int>(br.readBits(7));
            }
            for (int r = 0; r < rep && idx < hlit + hdist; ++r) {
              allLens[static_cast<size_t>(idx++)] = val;
            }
          }
        }
        litTree.build(std::vector<int>(allLens.begin(), allLens.begin() + hlit));
        distTree.build(std::vector<int>(allLens.begin() + hlit, allLens.end()));
      }

      while (true) {
        int sym = litTree.decode(br);
        if (sym < 256) {
          out.push_back(static_cast<uint8_t>(sym));
        } else if (sym == 256) {
          break;
        } else {
          int li = sym - 257;
          if (li < 0 || li >= 29) throw std::runtime_error("Bad length symbol");
          int length = lenBase[li] + static_cast<int>(br.readBits(lenExtra[li]));
          int di = distTree.decode(br);
          if (di < 0 || di >= 30) throw std::runtime_error("Bad distance symbol");
          int dist = distBase[di] + static_cast<int>(br.readBits(distExtra[di]));
          if (dist <= 0 || static_cast<size_t>(dist) > out.size()) throw std::runtime_error("Bad backreference distance");
          for (int k = 0; k < length; ++k) {
            out.push_back(out[out.size() - static_cast<size_t>(dist)]);
          }
        }
      }
    } else {
      throw std::runtime_error("Unsupported DEFLATE block type");
    }
  }
  return out;
}

} // namespace detail

inline std::vector<uint8_t> buildZipArchive(const std::vector<ZipEntry>& entries) {
  std::vector<uint8_t> out;
  std::vector<uint8_t> cd;

  for (const auto& e : entries) {
    uint32_t offset = static_cast<uint32_t>(out.size());
    uint32_t c = crc32(e.data.data(), e.data.size());
    uint32_t sz = static_cast<uint32_t>(e.data.size());
    uint16_t nameLen = static_cast<uint16_t>(e.name.size());

    // Local file header (STORED method 0 for fast, zero-dependency, JSZip-compatible output)
    writeU32(out, 0x04034B50U);
    writeU16(out, 20);
    writeU16(out, 0x0800); // UTF-8 filename flag
    writeU16(out, 0);      // compression method = STORED
    writeU16(out, 0);
    writeU16(out, 0);
    writeU32(out, c);
    writeU32(out, sz);
    writeU32(out, sz);
    writeU16(out, nameLen);
    writeU16(out, 0);
    out.insert(out.end(), e.name.begin(), e.name.end());
    out.insert(out.end(), e.data.begin(), e.data.end());

    // Central directory header
    writeU32(cd, 0x02014B50U);
    writeU16(cd, 20);
    writeU16(cd, 20);
    writeU16(cd, 0x0800);
    writeU16(cd, 0);
    writeU16(cd, 0);
    writeU16(cd, 0);
    writeU32(cd, c);
    writeU32(cd, sz);
    writeU32(cd, sz);
    writeU16(cd, nameLen);
    writeU16(cd, 0);
    writeU16(cd, 0);
    writeU16(cd, 0);
    writeU16(cd, 0);
    writeU32(cd, 0);
    writeU32(cd, offset);
    cd.insert(cd.end(), e.name.begin(), e.name.end());
  }

  uint32_t cdOffset = static_cast<uint32_t>(out.size());
  uint32_t cdSize = static_cast<uint32_t>(cd.size());
  out.insert(out.end(), cd.begin(), cd.end());

  // End of central directory
  writeU32(out, 0x06054B50U);
  writeU16(out, 0);
  writeU16(out, 0);
  writeU16(out, static_cast<uint16_t>(entries.size()));
  writeU16(out, static_cast<uint16_t>(entries.size()));
  writeU32(out, cdSize);
  writeU32(out, cdOffset);
  writeU16(out, 0);
  return out;
}

inline std::unordered_map<std::string, std::vector<uint8_t>> parseZipArchive(const std::vector<uint8_t>& zip) {
  if (zip.size() < 22) throw std::runtime_error("Invalid ZIP: too small");

  size_t eocdPos = std::string::npos;
  size_t minSearch = zip.size() > 65557 ? zip.size() - 65557 : 0;
  for (size_t i = zip.size() - 22; ; --i) {
    if (readU32(zip.data() + i) == 0x06054B50U) {
      eocdPos = i;
      break;
    }
    if (i == minSearch) break;
  }
  if (eocdPos == std::string::npos) throw std::runtime_error("Invalid ZIP: EOCD not found");

  uint16_t totalEntries = readU16(zip.data() + eocdPos + 10);
  uint32_t cdOffset = readU32(zip.data() + eocdPos + 16);

  std::unordered_map<std::string, std::vector<uint8_t>> result;
  size_t pos = cdOffset;
  for (uint16_t i = 0; i < totalEntries; ++i) {
    if (pos + 46 > zip.size() || readU32(zip.data() + pos) != 0x02014B50U) {
      throw std::runtime_error("Invalid ZIP central directory entry");
    }
    uint16_t method = readU16(zip.data() + pos + 10);
    uint32_t compSize = readU32(zip.data() + pos + 20);
    uint16_t nameLen = readU16(zip.data() + pos + 28);
    uint16_t extraLen = readU16(zip.data() + pos + 30);
    uint16_t commentLen = readU16(zip.data() + pos + 32);
    uint32_t lfhOffset = readU32(zip.data() + pos + 42);

    std::string name(reinterpret_cast<const char*>(zip.data() + pos + 46), nameLen);
    pos += 46 + nameLen + extraLen + commentLen;

    if (lfhOffset + 30 > zip.size() || readU32(zip.data() + lfhOffset) != 0x04034B50U) {
      throw std::runtime_error("Invalid local file header");
    }
    uint16_t lfhNameLen = readU16(zip.data() + lfhOffset + 26);
    uint16_t lfhExtraLen = readU16(zip.data() + lfhOffset + 28);
    size_t dataStart = lfhOffset + 30 + lfhNameLen + lfhExtraLen;
    if (dataStart + compSize > zip.size()) throw std::runtime_error("ZIP entry out of bounds");

    if (!name.empty() && name.back() == '/') continue;
    if (method == 0) {
      result[name] = std::vector<uint8_t>(zip.data() + dataStart, zip.data() + dataStart + compSize);
    } else if (method == 8) {
      result[name] = detail::inflateRaw(zip.data() + dataStart, compSize);
    } else {
      throw std::runtime_error("Unsupported ZIP compression method");
    }
  }
  return result;
}

} // namespace arke
