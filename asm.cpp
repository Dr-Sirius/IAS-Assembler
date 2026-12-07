#include <bits/stdc++.h>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <print>
#include <string>
#include <unordered_set>
#include <vector>

using std::ifstream;

bool WARN_NUM = false;
bool WARN_LINE = false;
bool WARN_OVER = false;
bool SHOW_INSTR = false;
bool SHOW_LINE = false;
bool FAIL_WHEN = false;

size_t FAIL_COUNT = 0;

std::vector<std::string> errorBuffer;
std::vector<std::string> fileContents;

std::string options = std::format(
    "Options:\n -help {:>33}\n -warn-num {:>50}\n -warn-line {:>56}\n "
    "-warn-over {:>52}\n "
    "-show-instr {:>32}\n -show-line {:>40}\n -failw=<val> {:>63}",
    "Display this information", "Output warning if program has multiple errors",
    "Output invalid OPCODES and the line number in source",
    "Output warning if different lines overwrite memory addresses",
    "Output instructions in binary", "Show entire line where error occured",
    "Fail assembling when after specified number or more of errors");

size_t errorCount = 0;

enum class TOKEN_TYPE { OPCODE, ARG, MARG, LOC, VAR, NONE };

enum class NTOKEN_TYPE { OPCODE, VAR, NONE };

struct int40_t {
private:
  int64_t val;

  int64_t normalize(int64_t v) { return (v << 24) >> 24; }

public:
  int40_t(int64_t num) : val(normalize(num)) {}
  int40_t() : val(0) {}

  int40_t(const int40_t &num) { val = num.val; }

  int40_t &operator=(const int &) { return *this; }

  int40_t operator+(const int40_t &rhs) { return int40_t(val + rhs.val); }
  int40_t operator-(const int40_t &rhs) { return int40_t(val - rhs.val); }
  int40_t operator*(const int40_t &rhs) { return int40_t(val * rhs.val); }
  int40_t operator/(const int40_t &rhs) { return int40_t(val / rhs.val); }
  int40_t operator%(const int40_t &rhs) { return int40_t(val % rhs.val); }
  int40_t operator++() {
    *this = int40_t(val + 1);
    return *this;
  }
  int40_t operator--() {
    *this = int40_t(val - 1);
    return *this;
  }

  int40_t &operator+=(const int40_t &rhs) {
    val += rhs.val;
    val = normalize(val);
    return *this;
  }

  int40_t &operator-=(const int40_t &rhs) {
    val -= rhs.val;
    val = normalize(val);
    return *this;
  }

  int40_t operator-() { return int40_t(-val); }

  auto operator<=>(const int40_t &rhs) const { return val <=> rhs.val; }
  bool operator==(const int40_t &rhs) const { return val == rhs.val; }

  int40_t operator&(const int40_t &rhs) { return int40_t(val & rhs.val); }
  int40_t operator|(const int40_t &rhs) { return int40_t(val | rhs.val); }
  int40_t operator<<(const int40_t &rhs) { return int40_t(val << rhs.val); }
  int40_t operator>>(const int40_t &rhs) { return int40_t(val >> rhs.val); }

  const int64_t getVal() const { return val; }
};

enum class BASE_OPCODE : int8_t {
  HALT = 0,
  LOAD = 1,
  ADD = 2,
  SUB = 3,
  MUL = 4,
  DIV = 5,
  JUMP = 6,
  STOR = 7,
  LSH = 8,
  RSH = 9,
  NONE = 10
};

enum OPCODES : int8_t {
  HALT = 0b0, // 0  - HALT
  // LOAD AC INSTRS
  LOAD_M = 0b00000001,     // 1  - load M into AC
  LOAD_NEGM = 0b00000010,  // 2  - load -M into AC
  LOAD_ABSM = 0b00000011,  // 3  - load |M| into AC
  LOAD_NABSM = 0b00000100, // 4  - load -|M| into AC

  // ADD/SUB INSTRS
  ADD_M = 0b00000101,    // 5  - Add M to AC, load result into AC
  SUB_M = 0b00000110,    // 6  - Sub M from AC, load result into AC
  ADD_MABS = 0b00000111, // 7  - Add |M| to AC, load result into AC
  SUB_MABS = 0b00001000, // 8  - Sub |M| from AC, load result into AC

  // LOAD MQ INSTRS
  LOAD_MQM = 0b00001001, // 9  - load M into MQ
  LOAD_MQ = 0b00001010,  // 10 - load MQ into AC

  // Mul/Div INSTRS
  MUL_M = 0b00001011, // 11 - Multiply MQ by M, Load upper 32 bits into AC,
                      // lower into MQ
  DIV_M = 0b00001100, // 12 - Divide MQ by M, load quotient into MQ, Remainder
                      // into AC

  // JUMP INSTRS
  JUMP_ML = 0b00001101,  // 13 - Unconditional jump to M left instr
  JUMP_MR = 0b00001110,  // 14 - Unconditional jump to M right instr
  JUMP_PML = 0b00001111, // 15 - If AC >= 0 jump to M left instr
  JUMP_PMR = 0b00010000, // 16 - If AC >= 0 jump to M right instr

  // Address Modify INSTRS
  STOR_ML = 0b00010010, // 18 - Replace M at left instr with AC
  STOR_MR = 0b00010011, // 19 - Replace M at right instr with AC

  LSH = 0b00010100, // 20 - Left Hand Shift, Multiply AC by 2
  RSH = 0b00010101, // 21 - Right Hand Shift, Divide AC by 2

  // Stor INSTR
  STOR_M = 0b00100001, // 33 - Store AC at M
};

/**
 * Struct for holding Token information
 *
 * #### Members:
 * `token`  - TOKEN_TYPE of Token
 * `val`    - string value of Token
 * `line`   - Line in source file where Token originates
 */
struct NToken {
  NTOKEN_TYPE type;
  int40_t val;
  int40_t loc;
  int32_t line = -1;
  OPCODES op;
};

struct INSTRUCTION {
  OPCODES opcode;
  int16_t operand = 0b0;
};

/**
 * @brief Converts string to a BASE_OPCODE enum
 *
 *
 * @param str String to be converted to BASE_OPCODE
 *
 * @return BASE_OPCODE enum representation of str
 *
 * #### Usage:
 * ```cpp
 * BASE_OPCODE base = strToBASEOPCODE("LOAD"); // returns BASE_OPCODE::LOAD
 * ```
 *
 **/
BASE_OPCODE strToBASEOPCODE(std::string str) {
  if (str == "HALT") {
    return BASE_OPCODE::HALT;
  }
  if (str == "LOAD") {
    return BASE_OPCODE::LOAD;
  }
  if (str == "ADD") {
    return BASE_OPCODE::ADD;
  }
  if (str == "SUB") {
    return BASE_OPCODE::SUB;
  }
  if (str == "MUL") {
    return BASE_OPCODE::MUL;
  }
  if (str == "DIV") {
    return BASE_OPCODE::DIV;
  }
  if (str == "JUMP") {
    return BASE_OPCODE::JUMP;
  }
  if (str == "STOR") {
    return BASE_OPCODE::STOR;
  }
  if (str == "LSH") {
    return BASE_OPCODE::LSH;
  }
  if (str == "RSH") {
    return BASE_OPCODE::RSH;
  }
  return BASE_OPCODE::NONE;
}

/**
 * @brief Removes comments from starting at ';' from string
 *
 *
 * @param line Line desired for removing comments
 * @return string containing no comments
 *
 * #### Usage:
 * ```cpp
   std::string line = "001 LOAD M(0) ADD M(2) ; A comment"
 * std::string noComments = removeComment(line); // returns "001 LOAD M(0) ADD
 M(2) "
 * ```
 *
 **/
std::string removeComment(std::string line) {
  std::string nString;
  for (const char &c : line) {
    if (c == ';')
      break;
    nString += c;
  }
  return nString;
}

/**
 * @brief Splits a string by space character
 *
 *
 * @param line A const ref to the desired string to be split
 * @return a vector of strings
 *
 * #### Usage:
 * ```cpp
   std::string line = "001 LOAD M(0) ADD M(2) ; A comment
 * std::vector<std::string> split = splitLine(line); // returns
 {"001","LOAD","M(0)","ADD","M(2)"}
 * ```
 *
 **/
std::vector<std::string> splitLine(const std::string &line) {

  std::stringstream stream(line);

  std::string temp;

  std::vector<std::string> split;

  while (stream >> temp)
    split.push_back(temp);

  return split;
}

/**
 * @brief Retrieves the argument from a string, returning the arg type as a
 string and mem arg as int40_t
 *
 *
 * @param str A const ref to the string containing the args
 * @return a pair consisting of string and int40_t, first being the arg type and
 the second being the memory arg
 *
 * #### Usage:
 * ```cpp
   std::string marg = "M(13,20:39)"
 * std::pair<std::string,int40_t> margVal = getMarg(marg); // returns
 {"M(20:39)",13}
 * ```
 * Another example
 * ```cpp
 * std::string marg = "|M(13)|"
 * std::pair<Token,Token> margVal = getMemArg(marg); // returns {"M()",13}
 * ```
 *
 **/
std::pair<std::string, int40_t> getMarg(const std::string &str) {
  std::string arg;
  std::string marg;

  bool stopDigits = false;

  for (int c = 0; c < str.length(); ++c) {
    if (isdigit(str[c]) && !stopDigits) {
      if (str[c + 1] == ',') {
        stopDigits = true;
      }
      marg += str[c];
    } else {
      if (str[c] == ',')
        continue;
      arg += str[c];
    }
  }

  if (marg == "") {
    return {arg, 0};
  }

  return {arg, int40_t(std::stoi(marg))};
}

bool isMarg(const std::string &str) {
  std::string arg;
  std::string marg;

  bool stopDigits = false;

  for (int c = 0; c < str.length(); ++c) {
    if (isdigit(str[c]) && !stopDigits) {
      if (str[c + 1] == ',') {
        stopDigits = true;
      }
      marg += str[c];
    } else {
      if (str[c] == ',')
        continue;
      arg += str[c];
    }
  }

  return arg != "" && marg != "";
}

/**
 * @brief Retrieves the LOAD OPCODES enum that corresponds with the string
 *
 *
 * @param val A const ref to the string containing a LOAD OPCODE
   @param line an int where the string/instr is found at
 * @return a LOAD OPCODES
 *
 * #### Usage:
 * ```cpp
   std::string str = "M()";
 * OPCODES opcode = getLoadOPCODE(str,0); // returns OPCODES::LOAD_M
 * ```
 **/
OPCODES getLoadOPCODE(const std::string &val, int line) {
  if (val == "M()")
    return OPCODES::LOAD_M;
  if (val == "-M()")
    return OPCODES::LOAD_NEGM;
  if (val == "|M()|")
    return OPCODES::LOAD_ABSM;
  if (val == "-|M()|")
    return OPCODES::LOAD_NABSM;

  if (val == "MQ")
    return OPCODES::LOAD_MQ;
  if (val == "MQM()")
    return OPCODES::LOAD_MQM;
  if (WARN_LINE)
    errorBuffer.push_back(std::format(
        "LINE {}:  \"LOAD {}\" IS NOT A VALID LOAD OPCODE", line, val));
  ++errorCount;
  return OPCODES::HALT;
}

/**
 * @brief Retrieves the Arithmetic OPCODES enum that corresponds with the
 BASE_OPCODE and string
 *
 * @param opcode a base opcode
 * @param val A const ref to the string containing an Arithmetic OPCODE
   @param line an int where the string/instr is found at
 * @return an Arithmetic OPCODES
 *
 * #### Usage:
 * ```cpp
   std::string str = "M()";
   BASE_OPCODE op = BASE_OPCODE::ADD;
 * OPCODES opcode = getArithOPCODE(op,str,0); // returns OPCODES::ADD_M
 * ```
 **/
OPCODES getArithOPCODE(BASE_OPCODE opcode, std::string val, int line) {
  if (opcode == BASE_OPCODE::ADD && val == "M()")
    return OPCODES::ADD_M;
  if (opcode == BASE_OPCODE::ADD && val == "|M()|")
    return OPCODES::ADD_MABS;
  if (opcode == BASE_OPCODE::ADD && WARN_LINE) {
    errorBuffer.push_back(std::format(
        "LINE {}:  \"ADD {}\" IS NOT A VALID ADD OPCODE", line, val));
  }

  if (opcode == BASE_OPCODE::SUB && val == "M()")
    return OPCODES::SUB_M;
  if (opcode == BASE_OPCODE::SUB && val == "|M()|")
    return OPCODES::SUB_MABS;
  if (opcode == BASE_OPCODE::SUB && WARN_LINE) {
    errorBuffer.push_back(std::format(
        "LINE {}:  \"SUB {}\" IS NOT A VALID SUB OPCODE", line, val));
  }

  if (opcode == BASE_OPCODE::MUL && val == "M()")
    return OPCODES::MUL_M;
  if (opcode == BASE_OPCODE::MUL && WARN_LINE) {
    errorBuffer.push_back(std::format(
        "LINE {}:  \"MUL {}\" IS NOT A VALID MUL OPCODE", line, val));
  }

  if (opcode == BASE_OPCODE::DIV && val == "M()")
    return OPCODES::DIV_M;
  if (opcode == BASE_OPCODE::DIV && WARN_LINE) {
    errorBuffer.push_back(std::format(
        "LINE {}:  \"DIV {}\" IS NOT A VALID DIV OPCODE", line, val));
  }
  ++errorCount;

  return OPCODES::HALT;
}

/**
 * @brief Retrieves the Jump OPCODES enum that corresponds with the BASE_OPCODE
 and string
 *
 * @param val A const ref to the string containing a Jump OPCODE
   @param line an int where the string/instr is found at
 * @return an Jump OPCODES
 *
 * #### Usage:
 * ```cpp
   std::string str = "+M(0:19)";
 * OPCODES opcode = getJumpOPCODE(str,0); // returns OPCODES::JUMP_PML
 * ```
 **/
OPCODES getJumpOPCODE(std::string val, int line) {
  if (val == "M(0:19)")
    return OPCODES::JUMP_ML;
  if (val == "M(20:39)")
    return OPCODES::JUMP_MR;

  if (val == "+M(0:19)")
    return OPCODES::JUMP_PML;
  if (val == "+M(20:39)")
    return OPCODES::JUMP_PMR;

  if (WARN_LINE)
    errorBuffer.push_back(std::format(
        "LINE {}: \"JUMP {}\" IS NOT A VALID JUMP OPCODE", line, val));
  ++errorCount;

  return OPCODES::HALT;
}

/**
 * @brief Retrieves the STOR OPCODES enum that corresponds with the string
 *
 *
 * @param val A const ref to the string containing a STOR OPCODE
   @param line an int where the string/instr is found at
 * @return a STOR OPCODES
 *
 * #### Usage:
 * ```cpp
   std::string str = "M()";
 * OPCODES opcode = getStorOPCODE(str,0); // returns OPCODES::STOR_M
 * ```
 **/
OPCODES getStorOPCODE(std::string val, int line) {
  if (val == "M()")
    return OPCODES::STOR_M;

  if (val == "M(8:19)")
    return OPCODES::STOR_ML;
  if (val == "M(28:39)")
    return OPCODES::STOR_MR;

  if (WARN_LINE)
    errorBuffer.push_back(std::format(
        "LINE {}:  \"STOR {}\" IS NOT A VALID STOR OPCODE", line, val));
  ++errorCount;

  return OPCODES::HALT;
}

/**
 * @brief Retrieves the OPCODES enum that corresponds with BASE_OPCODE and arg
 type
 *
 *
 * @param op A BASE_OPCODE opcode
   @param arg arg type of opcode
   @param line line where opcode is found
 * @return an OPCODES
 *
 * #### Usage:
 * ```cpp

   BASE_OPCODE bop = BASE_OPCODE::ADD;
   std::string arg = "M()";
 * OPCODES opcode = getOpCode(bop,arg); // returns OPCODES::ADD_M
 * ```
 **/
OPCODES getOpCode(BASE_OPCODE op, std::string arg, int32_t line) {
  switch (op) {
  case BASE_OPCODE::LOAD:
    return getLoadOPCODE(arg, line);
    break;

  case BASE_OPCODE::ADD:
    return getArithOPCODE(op, arg, line);
    break;

  case BASE_OPCODE::SUB:
    return getArithOPCODE(op, arg, line);
    break;

  case BASE_OPCODE::MUL:
    return getArithOPCODE(op, arg, line);
    break;

  case BASE_OPCODE::DIV:
    return getArithOPCODE(op, arg, line);
    break;

  case BASE_OPCODE::JUMP:
    return getJumpOPCODE(arg, line);
    break;

  case BASE_OPCODE::STOR:
    return getStorOPCODE(arg, line);
    break;

  case BASE_OPCODE::LSH:
    return OPCODES::LSH;
    break;

  case BASE_OPCODE::RSH:
    return OPCODES::RSH;
    break;
  case BASE_OPCODE::NONE:
    return OPCODES::HALT;
    break;
  default:
    return OPCODES::HALT;
    break;
  }
}

/**
 * @brief Converts number into binary string representation
 *
 *
 * @param n Number to be converted to binary string
 * @return 64-bit binary string representation of n
 *
 * #### Usage:

 * ```cpp
 * std::string bin = binString(11); // returns "0000 0000 0000 0000 0000 0000
 * 0000 0000 0000 0000 0000 0000 0000 0000
 * 0000 1011"
 * ```

 **/
std::string binString(int64_t n) {

  std::bitset<64> num(n);
  std::string bin = num.to_string();
  std::string nBin = "";
  unsigned short c = 0;

  for (auto it = bin.begin(); it != bin.end(); ++it) {
    if (c == 4) {
      nBin += " ";
      c = 0;
    }

    nBin += *it;

    ++c;
  }

  return nBin;
}

/**
 * @brief Converts number into binary string representation
 *
 *
 * @param n Number to be converted to binary string
 * @return 40-bit binary string representation of n
 *
 * #### Usage:
 * ```cpp
 * std::string bin = binString(11); // returns "0000 0000 0000 0000 0000 0000
 * 0000 0000 0000 1011"
 * ```
 **/
std::string binString(int40_t n) {

  std::bitset<40> num(n.getVal());
  std::string bin = num.to_string();
  std::string nBin = "";
  unsigned short c = 0;

  for (auto it = bin.begin(); it != bin.end(); ++it) {
    if (c == 4) {
      nBin += " ";
      c = 0;
    }

    nBin += *it;

    ++c;
  }

  return nBin;
}

/**
 * @brief Converts a line into NTokens and adds them to a provided vector of
 NTokens
 *
 *
 * @param tokens A ref to a vector of NTokens for the new tokens to be added to
 * @param inp a const ref to a vector of Strings to be tokenized
 * @param line an int representing the line number in the source file where the
 tokens are from
 *
 * #### Usage:
 * ```cpp
 * std::vector<NToken> tokens;
 * int lineNumber = 1;
 * while (getline(file, st)) {
 *
 *   std::string nString = removeComment(st);
 *  if (nString.length() > 0) {
 *     ntokenize(tokens, splitLine(nString),lineNumber);
 *   }
 *   ++lineNumber;
 * }
 * ```
 *
 * the vector of NTokens after running with a source file of `"001 LOAD M(0) ADD
 M(2)"`

  ```cpp
  {
    NToken{NTOKEN_TYPE::OPCODE,0,1,0,OPCODES::LOAD_M},
    NToken{NTOKEN_TYPE::OPCODE,2,1,0,OPCODES::ADD_M}
  }
  ```
 **/
void ntokensize(std::vector<NToken> &tokens,
                const std::vector<std::string> &inp, int line) {

  int40_t loc = int40_t(std::stoi(inp[0]));

  auto it = inp.begin() + 1;
  if (it + 1 == inp.end()) {
    tokens.push_back({.type = NTOKEN_TYPE::VAR,
                      .val = int40_t(std::stoi(*it)),
                      .loc = loc,
                      .line = line});
    return;
  }
  BASE_OPCODE base = BASE_OPCODE::NONE;
  BASE_OPCODE prevBase = BASE_OPCODE::NONE;

  while (it != inp.end()) {
    base = strToBASEOPCODE(*it);

    if (base != BASE_OPCODE::NONE) {
      prevBase = base;

      if (it + 1 == inp.end() ||
          strToBASEOPCODE(*(it + 1)) != BASE_OPCODE::NONE) {
        tokens.push_back({.type = NTOKEN_TYPE::OPCODE,
                          .val = 0,
                          .loc = loc,
                          .line = line,
                          .op = getOpCode(base, "", line)});
      }
      ++it;
      continue;
    }

    if (base == BASE_OPCODE::NONE) {
      NToken newToken;
      auto [arg, marg] = getMarg(*it);
      newToken.type = NTOKEN_TYPE::OPCODE;
      newToken.op = getOpCode(prevBase, arg, line);
      newToken.val = marg;
      newToken.line = line;
      newToken.loc = loc;
      tokens.push_back(newToken);
    }

    if (base == prevBase && !isMarg(*it)) {
      if (WARN_LINE)
        errorBuffer.push_back(
            std::format("LINE {}:  \"{}\" IS NOT A VALID OPCODE", line, *it));
      if (SHOW_LINE) {
        errorBuffer.push_back(
            std::format("\033[31merror: \033[0mInvalid OPCODE\n\t\t{} | "
                        "\033[90m{}\033[0m\n",
                        line, fileContents[line - 1]));

        ++errorCount;
      }
    }
    ++it;
  }
}

/**
 * @brief Loads given Instructions into 8 bytes (64-bit)
 *
 * @param address Memory address to load instructions
 * @param instr1 Instruction to be loaded into left hand side of memory block,
 * Defaults to HALT instruction
 * @param instr2 Instruction to be loaded into right hand side of memory
 * block, Defaults to HALT instruction
 *
 * #### Usage:
 * ```cpp
 * INSTRUCTION leftInstr =  {LOAD_M,0};
 * INSTRUCTION rightInstr = {ADD_M,10};
 * loadInstrIntoBytes(1,leftInstr,rightInstr); //returns int64_t == 0000 0000
 * 0001 0000 0000 0000 0000 0001 0000 0000 0101 0000 1010
 * ```
 *
 **/
int64_t loadInstrIntoBytes(int40_t address, INSTRUCTION instr1 = {HALT},
                           INSTRUCTION instr2 = {HALT}) {
  int40_t instruction = ((int64_t)instr1.opcode << 32) |
                        (instr1.operand << 20) |
                        ((int64_t)instr2.opcode << 12) | instr2.operand;
  int64_t mem = (address.getVal() << 40) | instruction.getVal();
  return mem;
}

/**
 * @brief Loads given Memory into 8 bytes (64-bit)
 *
 * @param address Memory address to load instructions
 * @param var value in memory to be loaded into bottom 40-bits of memory
 *
 * #### Usage:
 * ```cpp
 * loadMemIntoBytes(1,105); //returns int64_t == 0000 0000 0000 0001 0000 0000
 * 0000 0000 0000 0000 00000 0000 0011 0100
 * ```
 *
 **/
int64_t loadMemIntoBytes(int40_t address, int40_t var) {
  int64_t mem = (address.getVal() << 40) | (var.getVal() & 0xffffffffff);
  return mem;
}

/**
 * @brief Writes provided vector of signed 64-bits to binary file created with
 * given name and extension
 *
 * @param bytes vector of bytes to be written to file
 * @param fileName string containing name of desired file
 * @param extension string containing the desired extension for the file
 *
 * #### Usage:
 * ```cpp
 * std::vector<int64_t> vecOfBytes = ......;
 * writeBytesToFile(vecOfBytes, "hello",".bin"); // produces hello.bin
 * containing data from vecOfBytes
 * ```
 *
 **/
void writeBytesToFile(std::vector<int64_t> bytes, std::string fileName,
                      std::string extension) {
  std::ofstream output(fileName + "." + extension, std::ios::binary);
  if (!output.is_open()) {
    std::println("FILE ERROR");
    exit(1);
  }

  output.write((char *)&bytes[0], bytes.size() * sizeof(uint64_t));
  output.close();
}

std::vector<int64_t> tokensToVars(const std::vector<NToken> &tokens) {
  std::vector<int64_t> mem;

  for (const NToken &tk : tokens) {
    mem.push_back(loadMemIntoBytes(tk.loc, tk.val));
  }

  return mem;
}

std::vector<int64_t> tokensToInstrs(std::vector<NToken> &tokens) {
  std::vector<int64_t> mem;
  size_t tkSize = tokens.size();
  size_t instrsSize = tkSize % 2 != 0 ? tkSize + 1 : tkSize;
  std::vector<std::pair<INSTRUCTION, int40_t>> instrs(instrsSize);

  for (size_t i = 0; i < tkSize; ++i) {
    instrs[i] = {
        {.opcode = tokens[i].op, .operand = (int16_t)tokens[i].val.getVal()},
        tokens[i].loc};
  }

  for (size_t i = 0; i < instrsSize; i += 2) {
    mem.push_back(loadInstrIntoBytes(instrs[i].second, instrs[i].first,
                                     instrs[i + 1].first));
  }

  return mem;
}

/**
 * @brief Converts provided vector of NTokens to vector of ```int64_t``` bytes
 * and writes them to appropriate IAS map file. Memory tokens get written to a
 * bin file with the provided  with ```.imm``` extension. Instruction tokens
 get
 * written to a bin file with the provided  with ```.iim``` extension
 *
 * Is a wrapper around:
 * ```cpp
 * tokensToInstrs && tokensToVars
 * ```
 *
 * @param tokens vector of Tokens to be converted and written to file
 * @param fileName string containing desired name for ```.imm``` and
 ```.iim```
 * files
 * #### Usage:
 * ```cpp

 * std::vector<NTokens> tokens = ......;
 * convertTokensToBytes(tokens);

 * ```
 *
 **/
void tokensToBytes(const std::vector<NToken> &tokens, std::string fileName) {
  std::vector<NToken> memTokens;
  std::vector<NToken> instrs;

  auto it = tokens.begin();
  while (it != tokens.end()) {
    if (it->type == NTOKEN_TYPE::VAR) {
      memTokens.push_back(*it);
    } else if (it->type == NTOKEN_TYPE::OPCODE) {
      instrs.push_back(*it);
    }
    ++it;
  }

  std::vector<int64_t> instrBytes = tokensToInstrs(instrs);
  std::vector<int64_t> memBytes = tokensToVars(memTokens);

  if (SHOW_INSTR) {
    for (size_t i = 0; i < instrBytes.size(); ++i) {
      std::println("INSTRS: {}, VAL: {}", binString(instrBytes[i]),
                   instrBytes[i]);
    }
  }

  writeBytesToFile(memBytes, fileName, "imm");
  writeBytesToFile(instrBytes, fileName, "iim");
}

/**
 * @brief Removes the extension from a provided file string
 *
 * @param file string containing the file name + extension
 * #### Usage:
 * ```cpp
 * std::string file = "hello.txt";
 * removeExtension(file); // returns "hello"
 * ```
 *
 **/
std::string removeExtension(std::string file) {
  std::string str;
  for (const char &c : file) {
    if (c == '.') {
      break;
    } else {
      str += c;
    }
  }
  return str;
}

void setFlags(int argc, char *argv[]) {
  for (size_t i = 1; i < argc - 1; ++i) {
    if (!strcmp(argv[i], "-help")) {
      std::println("Usage: iasm [options] <IAS source file>");
      std::println("{}", options);
      exit(EXIT_SUCCESS);
    }
    if (!strcmp(argv[i], "-warn-num")) {
      WARN_NUM = true;
      continue;
    }
    if (!strcmp(argv[i], "-warn-line")) {
      WARN_LINE = true;
      continue;
    }

    if (!strcmp(argv[i], "-warn-over")) {
      WARN_OVER = true;
      continue;
    }

    if (!strcmp(argv[i], "-show-instr")) {
      SHOW_INSTR = true;
      continue;
    }

    if (!strcmp(argv[i], "-show-line")) {
      SHOW_LINE = true;
      continue;
    }

    if (std::filesystem::exists(argv[i])) {
      std::println("ERROR: FILE: <IAS source file> must NOT come before "
                   "arguments \nAssembler terminated",
                   argv[i]);
      exit(EXIT_FAILURE);
    }

    std::string arg = argv[i];

    std::string failArg;

    std::string failArgNum;

    for (const char &c : arg) {
      if (failArg == "-failw=") {
        FAIL_WHEN = true;
      }
      if (FAIL_WHEN) {
        failArgNum += c;
      } else {
        failArg += c;
      }
    }
    if (FAIL_WHEN) {
      FAIL_COUNT = std::stoi(failArgNum);
      continue;
    }

    std::println("ERROR: UNKOWN OPTION: \"{}\"\nAssembler terminated", argv[i]);
    exit(EXIT_FAILURE);
  }
}

int main(int argc, char *argv[]) {

  if (argc == 1) {
    std::println("ERROR: no input files");
    std::println("Expected: iasm [options] <IAS source file>");
    std::println("{}", options);
    return EXIT_FAILURE;
  }

  if (argc == 2 && !strcmp(argv[1], "-help")) {
    std::println("Usage: iasm [options] <IAS source file>");
    std::println("{}", options);
    return EXIT_SUCCESS;
  }

  setFlags(argc, argv);

  // if (argc > 6) {
  // std::println("ERROR: too many args");
  // std::println("Expected: iasm [options] <IAS source file>");
  // std::println("{}", options);
  // return EXIT_FAILURE;
  // }

  if (!std::filesystem::exists(argv[argc - 1])) {
    std::println(
        "ERROR: FILE: \"{}\" is not a valid file\nAssembler terminated",
        argv[argc - 1]);
    return EXIT_FAILURE;
  }

  ifstream file(argv[argc - 1]);
  std::string st;
  // std::vector<Token> tokens;
  std::vector<NToken> tk;
  int lineNumber = 1;
  while (getline(file, st)) {

    std::string nString = removeComment(st);

    fileContents.push_back(nString);

    if (nString.length() > 0) {
      // tokenize(tokens, splitLine(nString), lineNumber);
      ntokensize(tk, splitLine(nString), lineNumber);
    }
    ++lineNumber;
  }

  // for (const NToken &t : tk) {
  // std::println("TYPE: {}, VAL: {}, LOC: {}, LINE: {}, OP: {}",
  // (int32_t)t.type, t.val.getVal(), t.loc.getVal(), t.line,
  // (int8_t)t.op);
  // }

  // convertTokensToBytes(tokens, removeExtension(argv[argc - 1]));

  bool over = false;
  std::set<int64_t> locs;
  std::unordered_set<int32_t> overLine;
  if (WARN_OVER) {

    for (size_t x = 0; x < tk.size(); ++x) {
      for (size_t y = x + 1; y < tk.size(); ++y) {
        if (tk[x].loc == tk[y].loc &&
            (tk[x].type != tk[y].type || tk[x].line != tk[y].line)) {
          over = true;
          locs.insert(tk[x].loc.getVal());
          overLine.insert(tk[x].line);
          overLine.insert(tk[y].line);
        }
      }
    }
  }

  tokensToBytes(tk, removeExtension(argv[argc - 1]));

  if (WARN_LINE && errorCount > 0) {
    std::println("\nErrors:");
    for (std::string s : errorBuffer) {
      std::println("\t{}", s);
    }
  }

  if (over) {
    errorCount++;
    std::vector<int64_t> ov(overLine.begin(), overLine.end());
    std::println("\n\033[31mERROR:\033[0m There is {} overwrite(s) at memory "
                 "location(s):\033[0m {}\t",
                 locs.size(), locs);

    for (size_t l = 0; l < ov.size(); l += 2) {
      std::println("\t\033[33mOverwrite on lines:\033[0m "
                   "{}|\033[90m{}\033[0m&& \033[0m {}|\033[90m{}",
                   ov[l], fileContents[ov[l] - 1], ov[l + 1],
                   fileContents[ov[l + 1] - 1]);
    }
  }

  if (WARN_NUM && errorCount > 0) {
    std::println("\n\033[33mWARNING:\033[34m program assembled with \033[31m{} "
                 "\033[34merrors\nProgram may not run correctly!",
                 errorCount);
  }

  if (FAIL_WHEN && errorCount >= FAIL_COUNT) {
    std::println("\n\033[31mAssembling Failed");
    return EXIT_FAILURE;
  }

  std::println("\n\033[32mAssembling Success");

  return 0;
}
