// dxbcfix: corrige os shaders de resolve do SDK (arrays DXBC em .h) para o formato de render target k_16_16
// (ponto fixo com sinal, faixa -32..32): depois de "mul x, 32/32767" o limite inferior era "max x, -1.0", o que
// cortava todo valor abaixo de -1 (no Mercenaries 2 a altura das ondas da agua -> agua ~200 m fora do lugar).
// Troca esse -1.0 por -32.0 (mesma correcao do Xenia Canary, commit 2eea146, mar/2026) e recalcula o checksum DXBC.
// Uso: dxbcfix <arquivo.h> [--check]   (--check so confere o checksum e conta os pontos, sem gravar)
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace {

// ---- MD5 (transformacao padrao) ----
struct Md5 {
  uint32_t s[4] = {0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476};
  uint8_t buf[64];
  size_t n = 0;
  static uint32_t rol(uint32_t x, int c) { return (x << c) | (x >> (32 - c)); }
  void block(const uint8_t* p) {
    static const uint32_t K[64] = {
        0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
        0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
        0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
        0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
        0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
        0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
        0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
        0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391};
    static const int R[64] = {7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22,
                              5, 9,  14, 20, 5, 9,  14, 20, 5, 9,  14, 20, 5, 9,  14, 20,
                              4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23,
                              6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21};
    uint32_t w[16];
    for (int i = 0; i < 16; ++i) w[i] = p[i * 4] | (p[i * 4 + 1] << 8) | (p[i * 4 + 2] << 16) | (uint32_t(p[i * 4 + 3]) << 24);
    uint32_t a = s[0], b = s[1], c = s[2], d = s[3];
    for (int i = 0; i < 64; ++i) {
      uint32_t f; int g;
      if (i < 16) { f = (b & c) | (~b & d); g = i; }
      else if (i < 32) { f = (d & b) | (~d & c); g = (5 * i + 1) % 16; }
      else if (i < 48) { f = b ^ c ^ d; g = (3 * i + 5) % 16; }
      else { f = c ^ (b | ~d); g = (7 * i) % 16; }
      const uint32_t t = d; d = c; c = b;
      b = b + rol(a + f + K[i] + w[g], R[i]);
      a = t;
    }
    s[0] += a; s[1] += b; s[2] += c; s[3] += d;
  }
  void update(const void* data, size_t len) {
    const uint8_t* p = static_cast<const uint8_t*>(data);
    while (len--) { buf[n++] = *p++; if (n == 64) { block(buf); n = 0; } }
  }
};

// Checksum DXBC (MD5 com o preenchimento proprio da Microsoft), sobre os bytes a partir do offset 20.
void DxbcChecksum(const uint8_t* data, uint32_t size, uint32_t out[4]) {
  const uint32_t bits = size * 8, padded = (bits >> 2) | 1, last = size % 64;
  static const uint8_t kPad[64] = {0x80};
  Md5 m;
  m.update(data, size - last);
  if (last >= 56) {
    m.update(data + size - last, last);
    m.update(kPad, 64 - last);
    uint32_t tail[16] = {};
    tail[0] = bits;
    tail[15] = padded;
    m.update(tail, 64);
  } else {
    m.update(&bits, 4);
    if (last) m.update(data + size - last, last);
    const uint32_t pad = 64 - last - 4 - 4;
    m.update(kPad, pad);
    m.update(&padded, 4);
  }
  std::memcpy(out, m.s, 16);
}

uint32_t Rd(const std::vector<uint8_t>& b, size_t o) { uint32_t v; std::memcpy(&v, &b[o], 4); return v; }
void Wr(std::vector<uint8_t>& b, size_t o, uint32_t v) { std::memcpy(&b[o], &v, 4); }

}  // namespace

int main(int argc, char** argv) {
  if (argc < 2) { std::fprintf(stderr, "uso: dxbcfix <arquivo.h> [--check]\n"); return 2; }
  const bool check = argc > 2 && !std::strcmp(argv[2], "--check");
  std::ifstream in(argv[1], std::ios::binary);
  std::stringstream ss; ss << in.rdbuf();
  const std::string text = ss.str();
  const size_t lb = text.find('{'), rb = text.rfind('}');
  if (lb == std::string::npos || rb == std::string::npos) { std::fprintf(stderr, "sem array\n"); return 1; }
  std::vector<uint8_t> b;
  {
    std::string body = text.substr(lb + 1, rb - lb - 1);
    for (char& c : body) if (c == ',') c = ' ';
    std::istringstream is(body);
    unsigned v;
    while (is >> v) b.push_back(static_cast<uint8_t>(v));
  }
  if (b.size() < 32 || std::memcmp(b.data(), "DXBC", 4)) { std::fprintf(stderr, "%s: nao e DXBC\n", argv[1]); return 1; }
  uint32_t h[4];
  DxbcChecksum(b.data() + 20, static_cast<uint32_t>(b.size() - 20), h);
  const bool ok = !std::memcmp(h, b.data() + 4, 16);
  // Procura "mul ..., l(32/32767 x4)" seguido de perto por "max ..., l(-1.0 ...)": troca os -1.0 desse max por -32.0.
  int fixes = 0;
  for (size_t i = 0; i + 16 <= b.size(); i += 4) {
    if (Rd(b, i) == 0x3A800100u && Rd(b, i + 4) == 0x3A800100u && Rd(b, i + 8) == 0x3A800100u && Rd(b, i + 12) == 0x3A800100u) {
      // O max vem logo depois (opcode + operandos ~ 6-8 tokens); procura o primeiro -1.0 nos 16 tokens seguintes.
      for (size_t j = i + 16; j < i + 16 + 64 && j + 4 <= b.size(); j += 4) {
        if (Rd(b, j) == 0xBF800000u) {
          for (size_t k = j; k < j + 16 && k + 4 <= b.size(); k += 4)
            if (Rd(b, k) == 0xBF800000u) { if (!check) Wr(b, k, 0xC2000000u); ++fixes; }
          break;
        }
      }
      i += 12;
    }
  }
  std::printf("%s: checksum original %s, pontos -1.0 -> -32.0: %d\n", argv[1], ok ? "OK" : "DIFERENTE", fixes);
  if (check || !fixes) return ok ? 0 : 1;
  if (!ok) { std::fprintf(stderr, "checksum original nao confere: algoritmo errado, nada gravado\n"); return 1; }
  DxbcChecksum(b.data() + 20, static_cast<uint32_t>(b.size() - 20), h);
  std::memcpy(b.data() + 4, h, 16);
  std::string out = text.substr(0, lb + 1) + "\n   ";
  for (size_t i = 0; i < b.size(); ++i) {
    out += " " + std::to_string(b[i]) + ",";
    if (i % 19 == 18) out += "\n   ";
  }
  out += "\n" + text.substr(rb);
  std::ofstream(argv[1], std::ios::binary) << out;
  return 0;
}
