#include "ps5vm/tools/assembler.h"
#include "ps5vm/utils/binary.h"
#include "ps5vm/utils/string.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <limits>
#include <sstream>
#include <unordered_map>
#include <vector>

namespace ps5vm {

namespace {

struct AsmProgram {
  std::vector<uint8_t> code;
  std::vector<uint8_t> data;
  std::unordered_map<std::string, uint64_t> labels;
  struct FixupU64 {
    bool in_code = false;
    size_t offset = 0;
    std::string label;
  };
  std::vector<FixupU64> fixups_u64;
  std::string entry_label;
  uint64_t entry = 0;
};

bool parse_reg(std::string_view t, uint8_t& out) {
  std::string s = trim(t);
  if (s.size() < 2) return false;
  if (s[0] != 'r' && s[0] != 'R') return false;
  char* end = nullptr;
  long v = std::strtol(s.c_str() + 1, &end, 10);
  if (!end || *end != '\0') return false;
  if (v < 0 || v > 7) return false;
  out = static_cast<uint8_t>(v);
  return true;
}

bool parse_imm(std::string_view t, uint64_t& out) {
  std::string s = trim(t);
  if (s.empty()) return false;
  int base = 10;
  if (s.size() > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) base = 16;
  char* end = nullptr;
  unsigned long long v = std::strtoull(s.c_str(), &end, base);
  if (!end || *end != '\0') return false;
  out = static_cast<uint64_t>(v);
  return true;
}

bool is_ident_char(char c) {
  return std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '.';
}

std::string parse_label_def(std::string_view line) {
  auto s = trim(line);
  if (s.empty()) return {};
  if (s.back() != ':') return {};
  s.pop_back();
  if (s.empty()) return {};
  for (char c : s) {
    if (!is_ident_char(c)) return {};
  }
  return s;
}

std::vector<std::string> split_tokens(std::string_view line) {
  std::vector<std::string> tok;
  std::string cur;
  bool in_str = false;
  for (size_t i = 0; i < line.size(); i++) {
    char c = line[i];
    if (c == '"') {
      in_str = !in_str;
      cur.push_back(c);
      continue;
    }
    if (!in_str && (c == ' ' || c == '\t' || c == ',')) {
      if (!cur.empty()) {
        tok.push_back(cur);
        cur.clear();
      }
      continue;
    }
    cur.push_back(c);
  }
  if (!cur.empty()) tok.push_back(cur);
  return tok;
}

bool parse_string_literal(std::string_view t, std::string& out) {
  std::string s = trim(t);
  if (s.size() < 2 || s.front() != '"' || s.back() != '"') return false;
  std::string inner = s.substr(1, s.size() - 2);
  std::string res;
  for (size_t i = 0; i < inner.size(); i++) {
    char c = inner[i];
    if (c == '\\' && i + 1 < inner.size()) {
      char n = inner[i + 1];
      if (n == 'n') {
        res.push_back('\n');
        i++;
      } else if (n == 'r') {
        res.push_back('\r');
        i++;
      } else if (n == 't') {
        res.push_back('\t');
        i++;
      } else if (n == '\\') {
        res.push_back('\\');
        i++;
      } else if (n == '"') {
        res.push_back('"');
        i++;
      } else {
        res.push_back(c);
      }
    } else {
      res.push_back(c);
    }
  }
  out = res;
  return true;
}

bool assemble_text(const std::string& text, AsmProgram& prog, std::string& err) {
  constexpr uint64_t data_base = 0x00200000;
  auto lines = split_lines(text);
  enum class Section { Text, Data };
  Section sec = Section::Text;

  auto define_label = [&](const std::string& name, uint64_t value) -> bool {
    if (prog.labels.find(name) != prog.labels.end()) {
      err = "duplicate label: " + name;
      return false;
    }
    prog.labels[name] = value;
    return true;
  };

  auto emit_u64_or_label = [&](std::vector<uint8_t>& out, std::string_view token) {
    uint64_t imm = 0;
    if (parse_imm(token, imm)) {
      write_u64(out, imm);
      return;
    }
    std::string name = trim(token);
    size_t at = out.size();
    write_u64(out, 0);
    prog.fixups_u64.push_back({&out == &prog.code, at, name});
  };

  for (size_t li = 0; li < lines.size(); li++) {
    std::string line = lines[li];
    auto hash = line.find('#');
    if (hash != std::string::npos) line = line.substr(0, hash);
    line = trim(line);
    if (line.empty()) continue;

    if (line == ".text") {
      sec = Section::Text;
      continue;
    }
    if (line == ".data") {
      sec = Section::Data;
      continue;
    }
    if (line.rfind(".entry", 0) == 0) {
      auto tok = split_tokens(line);
      if (tok.size() != 2) {
        err = "bad .entry";
        return false;
      }
      prog.entry = 0;
      prog.entry_label = trim(tok[1]);
      continue;
    }

    if (auto lab = parse_label_def(line); !lab.empty()) {
      if (sec == Section::Text) {
        if (!define_label(lab, static_cast<uint64_t>(prog.code.size()))) return false;
      } else {
        if (!define_label(lab, data_base + static_cast<uint64_t>(prog.data.size()))) return false;
      }
      continue;
    }

    auto tok = split_tokens(line);
    if (tok.empty()) continue;

    if (sec == Section::Data) {
      if (tok[0] == ".ascii" || tok[0] == ".asciiz") {
        if (tok.size() != 2) {
          err = "bad .ascii";
          return false;
        }
        std::string str;
        if (!parse_string_literal(tok[1], str)) {
          err = "bad string literal";
          return false;
        }
        prog.data.insert(prog.data.end(), str.begin(), str.end());
        if (tok[0] == ".asciiz") prog.data.push_back(0);
        continue;
      }
      if (tok[0] == ".u64") {
        if (tok.size() != 2) {
          err = "bad .u64";
          return false;
        }
        emit_u64_or_label(prog.data, tok[1]);
        continue;
      }
      err = "unknown data directive";
      return false;
    }

    std::string op = tok[0];
    std::transform(op.begin(), op.end(), op.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (op == "nop") {
      prog.code.push_back(0x00);
      continue;
    }
    if (op == "movi") {
      if (tok.size() != 3) {
        err = "bad movi";
        return false;
      }
      uint8_t r = 0;
      if (!parse_reg(tok[1], r)) {
        err = "bad reg";
        return false;
      }
      prog.code.push_back(0x01);
      prog.code.push_back(r);
      emit_u64_or_label(prog.code, tok[2]);
      continue;
    }
    if (op == "add") {
      if (tok.size() != 3) {
        err = "bad add";
        return false;
      }
      uint8_t dst = 0, src = 0;
      if (!parse_reg(tok[1], dst) || !parse_reg(tok[2], src)) {
        err = "bad reg";
        return false;
      }
      prog.code.push_back(0x02);
      prog.code.push_back(dst);
      prog.code.push_back(src);
      continue;
    }
    if (op == "mov") {
      if (tok.size() != 3) {
        err = "bad mov";
        return false;
      }
      uint8_t dst = 0, src = 0;
      if (!parse_reg(tok[1], dst) || !parse_reg(tok[2], src)) {
        err = "bad reg";
        return false;
      }
      prog.code.push_back(0x08);
      prog.code.push_back(dst);
      prog.code.push_back(src);
      continue;
    }
    if (op == "sub") {
      if (tok.size() != 3) {
        err = "bad sub";
        return false;
      }
      uint8_t dst = 0, src = 0;
      if (!parse_reg(tok[1], dst) || !parse_reg(tok[2], src)) {
        err = "bad reg";
        return false;
      }
      prog.code.push_back(0x09);
      prog.code.push_back(dst);
      prog.code.push_back(src);
      continue;
    }
    if (op == "xor") {
      if (tok.size() != 3) {
        err = "bad xor";
        return false;
      }
      uint8_t dst = 0, src = 0;
      if (!parse_reg(tok[1], dst) || !parse_reg(tok[2], src)) {
        err = "bad reg";
        return false;
      }
      prog.code.push_back(0x0A);
      prog.code.push_back(dst);
      prog.code.push_back(src);
      continue;
    }
    if (op == "load") {
      if (tok.size() != 3) {
        err = "bad load";
        return false;
      }
      uint8_t dst = 0, areg = 0;
      if (!parse_reg(tok[1], dst) || !parse_reg(tok[2], areg)) {
        err = "bad reg";
        return false;
      }
      prog.code.push_back(0x03);
      prog.code.push_back(dst);
      prog.code.push_back(areg);
      continue;
    }
    if (op == "store") {
      if (tok.size() != 3) {
        err = "bad store";
        return false;
      }
      uint8_t src = 0, areg = 0;
      if (!parse_reg(tok[1], src) || !parse_reg(tok[2], areg)) {
        err = "bad reg";
        return false;
      }
      prog.code.push_back(0x04);
      prog.code.push_back(src);
      prog.code.push_back(areg);
      continue;
    }
    if (op == "load8") {
      if (tok.size() != 3) {
        err = "bad load8";
        return false;
      }
      uint8_t dst = 0, areg = 0;
      if (!parse_reg(tok[1], dst) || !parse_reg(tok[2], areg)) {
        err = "bad reg";
        return false;
      }
      prog.code.push_back(0x10);
      prog.code.push_back(dst);
      prog.code.push_back(areg);
      continue;
    }
    if (op == "store8") {
      if (tok.size() != 3) {
        err = "bad store8";
        return false;
      }
      uint8_t src = 0, areg = 0;
      if (!parse_reg(tok[1], src) || !parse_reg(tok[2], areg)) {
        err = "bad reg";
        return false;
      }
      prog.code.push_back(0x11);
      prog.code.push_back(src);
      prog.code.push_back(areg);
      continue;
    }
    if (op == "syscall") {
      if (tok.size() != 2) {
        err = "bad syscall";
        return false;
      }
      uint64_t imm = 0;
      if (!parse_imm(tok[1], imm) || imm > std::numeric_limits<uint32_t>::max()) {
        err = "bad syscall id";
        return false;
      }
      prog.code.push_back(0x05);
      write_u32(prog.code, static_cast<uint32_t>(imm));
      continue;
    }
    if (op == "jmp") {
      if (tok.size() != 2) {
        err = "bad jmp";
        return false;
      }
      uint64_t imm = 0;
      if (!parse_imm(tok[1], imm)) {
        err = "bad rel";
        return false;
      }
      int64_t simm = static_cast<int64_t>(imm);
      if (simm > std::numeric_limits<int32_t>::max() || simm < std::numeric_limits<int32_t>::min()) {
        err = "rel out of range";
        return false;
      }
      prog.code.push_back(0x06);
      write_u32(prog.code, static_cast<uint32_t>(static_cast<int32_t>(simm)));
      continue;
    }
    if (op == "jz") {
      if (tok.size() != 3) {
        err = "bad jz";
        return false;
      }
      uint8_t r = 0;
      if (!parse_reg(tok[1], r)) {
        err = "bad reg";
        return false;
      }
      uint64_t imm = 0;
      if (!parse_imm(tok[2], imm)) {
        err = "bad rel";
        return false;
      }
      int64_t simm = static_cast<int64_t>(imm);
      if (simm > std::numeric_limits<int32_t>::max() || simm < std::numeric_limits<int32_t>::min()) {
        err = "rel out of range";
        return false;
      }
      prog.code.push_back(0x07);
      prog.code.push_back(r);
      write_u32(prog.code, static_cast<uint32_t>(static_cast<int32_t>(simm)));
      continue;
    }
    if (op == "halt") {
      prog.code.push_back(0xFF);
      continue;
    }
    err = "unknown opcode";
    return false;
  }

  for (auto& fx : prog.fixups_u64) {
    auto it = prog.labels.find(fx.label);
    if (it == prog.labels.end()) {
      err = "unknown label: " + fx.label;
      return false;
    }
    uint64_t v = it->second;
    std::vector<uint8_t> tmp;
    tmp.reserve(8);
    write_u64(tmp, v);
    if (fx.in_code) {
      if (fx.offset + 8 > prog.code.size()) {
        err = "fixup out of range";
        return false;
      }
      std::copy(tmp.begin(), tmp.end(), prog.code.begin() + static_cast<std::ptrdiff_t>(fx.offset));
    } else {
      if (fx.offset + 8 > prog.data.size()) {
        err = "fixup out of range";
        return false;
      }
      std::copy(tmp.begin(), tmp.end(), prog.data.begin() + static_cast<std::ptrdiff_t>(fx.offset));
    }
  }

  if (prog.entry != 0) return true;
  if (!prog.entry_label.empty()) {
    auto it = prog.labels.find(prog.entry_label);
    if (it == prog.labels.end()) {
      err = "unknown entry label: " + prog.entry_label;
      return false;
    }
    prog.entry = it->second;
  }
  if (prog.entry == 0 && prog.labels.find("main") != prog.labels.end()) prog.entry = prog.labels["main"];
  return true;
}

bool write_format_a(const AsmProgram& p, std::string_view out_path, std::string& err) {
  std::vector<uint8_t> out;
  out.reserve(24 + p.code.size() + p.data.size());
  out.push_back('P');
  out.push_back('5');
  out.push_back('A');
  out.push_back('0');
  write_u32(out, 1);
  write_u64(out, p.entry);
  write_u32(out, static_cast<uint32_t>(p.code.size()));
  write_u32(out, static_cast<uint32_t>(p.data.size()));
  out.insert(out.end(), p.code.begin(), p.code.end());
  out.insert(out.end(), p.data.begin(), p.data.end());

  std::ofstream f(std::filesystem::path(out_path), std::ios::binary);
  if (!f) {
    err = "failed to create output file";
    return false;
  }
  if (!out.empty()) f.write(reinterpret_cast<const char*>(out.data()), static_cast<std::streamsize>(out.size()));
  if (!f) {
    err = "failed to write output file";
    return false;
  }
  return true;
}

} // namespace

AssembleResult assemble_file(std::string_view input_path, const AssembleOptions& opt) {
  AssembleResult ar;
  std::ifstream f(std::filesystem::path(input_path), std::ios::binary);
  if (!f) {
    ar.error = "failed to open input";
    return ar;
  }
  std::ostringstream oss;
  oss << f.rdbuf();
  if (!f) {
    ar.error = "failed to read input";
    return ar;
  }
  AsmProgram p;
  std::string err;
  if (!assemble_text(oss.str(), p, err)) {
    ar.error = err;
    return ar;
  }
  if (!write_format_a(p, opt.output_path, err)) {
    ar.error = err;
    return ar;
  }
  return ar;
}

} // namespace ps5vm
