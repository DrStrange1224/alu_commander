#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <bitset>
#include <iomanip>

using namespace std;

enum SRC {
    B = 0,
    KB = 3,
    PC = 2,
    MBR = 1
};

enum class JMP {
    FALSE = 0,
    TRUE = 1
};

enum class DEST {
    FALSE = 0,
    TRUE = 1
};

enum class ALU {
    PASS = 0,
    SRC_PASS = 1,
    INC = 2,
    SRC_INC = 3,
    ADD = 4,
    SUB = 5,
    AND = 6,
    OR = 7
};

string trim(const string& str) {
    int first = str.find_first_not_of(" \t\r\n");
    if (first == string::npos) return "";
    int last = str.find_last_not_of(" \t\r\n");
    return str.substr(first, last - first + 1);
}

vector<string> splitCommandLine(const string& line) {
    string clean = string(line.size(),' ');
    transform(line.begin(), line.end(), clean.begin(), [](unsigned char c) { return (c == ',') ? ' ' : tolower(c); });
    istringstream iss(clean);
    vector<string> tokens;
    string token;
    while (iss >> token) {
        tokens.push_back(token);
    }
    return tokens;
}

string toBinary(int value, int bits) {
    string s = bitset<16>(value).to_string();
    return s.substr(16 - bits);
}

const string READ_PATH = "src/in.asm";
const string WRITE_PATH = "src/out.hex";
const string WRITE_BIN_PATH = "src/out.bin";

int main() {
    ifstream infile(READ_PATH);
    if (!infile.is_open()) {
        cerr << "Error: cannot open " << READ_PATH << endl;
        return 1;
    }

    map<string, int> labelAddr;
    vector<string> sourceLines;
    vector<int> origLineNumbers;
    int addr = 0;
    string line;
    int lineNum = 0;

    while (getline(infile, line)) {
        lineNum++;
        string trimmed = trim(line);
        if (trimmed.empty() || trimmed[0] == ';') continue;

        if (trimmed.back() == ':') {
            string label = trimmed.substr(0, trimmed.length() - 1);
            if (labelAddr.find(label) != labelAddr.end()) {
                cerr << "Warning: duplicate label '" << label << "' at line " << lineNum << endl;
            }
            labelAddr[label] = addr;
            continue;
        }

        sourceLines.push_back(trimmed);
        origLineNumbers.push_back(lineNum);
        addr++;
    }
    infile.close();

    int numInstr = sourceLines.size();
    vector<int> microcommands(numInstr, 0);

    for (int i = 0; i < numInstr; i++) {
        string instr = sourceLines[i];
        vector<string> tokens = splitCommandLine(instr);
        if (tokens.empty()) continue;

        int nextAddr = (i + 1) & 0x1F;
        JMP jump = JMP::FALSE;
        ALU alu = ALU::PASS;
        DEST dest_pc = DEST::FALSE, dest_mbr = DEST::FALSE, dest_out = DEST::FALSE, dest_b = DEST::FALSE, dest_a = DEST::FALSE;
        SRC src = SRC::B;

        string op = tokens[0];
        if (op == "jmp") {
            if (tokens.size() < 2) {
                cerr << "Error: JMP missing label at line " << origLineNumbers[i] << endl;
                continue;
            }
            string label = tokens[1];
            if (labelAddr.find(label) == labelAddr.end()) {
                cerr << "Error: undefined label '" << label << "' at line " << origLineNumbers[i] << endl;
                continue;
            }
            nextAddr = labelAddr[label] & 0x1F;
            jump = JMP::TRUE;
        }
        else {
            if (op == "pass") {
                if (tokens.size() < 2) {
                    cerr << "Error: incomplete PASS instruction at line " << origLineNumbers[i] << endl;
                    continue;
                }

                string subtype = tokens[1];
                if (subtype == "a") {
                    alu = ALU::PASS;
                }
                else if (subtype == "src") {
                    alu = ALU::SRC_PASS;
                }
                else {
                    cerr << "Error: unknown PASS subtype '" << subtype << "' at line " << origLineNumbers[i] << endl;
                    continue;
                }

                int idx = 2;
                for (; idx < tokens.size() && tokens[idx] != "from"; idx++) {
                    if (tokens[idx] == "pc") dest_pc = DEST::TRUE;
                    else if (tokens[idx] == "mbr") dest_mbr = DEST::TRUE;
                    else if (tokens[idx] == "out") dest_out = DEST::TRUE;
                    else if (tokens[idx] == "b") dest_b = DEST::TRUE;
                    else if (tokens[idx] == "a") dest_a = DEST::TRUE;
                    else cerr << "Error: unknown destination register '" << tokens[idx] << "' at line " << origLineNumbers[i] << endl;
                }

                if (alu == ALU::SRC_PASS && idx < tokens.size() && tokens[idx] == "from") {
                    idx++;
                    if (idx == tokens.size()) {
                        cerr << "Error: missing source after FROM at line " << origLineNumbers[i] << endl;
                    }
                    else {
                        if (tokens[idx] == "bus0") src = SRC::B;
                        else if (tokens[idx] == "kb") src = SRC::KB;
                        else if (tokens[idx] == "pc") src = SRC::PC;
                        else if (tokens[idx] == "bus3") src = SRC::MBR;
                        else cerr << "Error: unknown source '" << tokens[idx] << "' at line " << origLineNumbers[i] << endl;
                    }
                }
            }

            else if (op == "inc") {
                if (tokens.size() < 2) {
                    cerr << "Error: incomplete INC instruction at line " << origLineNumbers[i] << endl;
                    continue;
                }

                if (tokens[1] == "a") {
                    alu = ALU::INC;
                    dest_a = DEST::TRUE;
                }
                else if (tokens[1] == "b") {
                    alu = ALU::INC;
                    dest_b = DEST::TRUE;
                }
                else if (tokens[1] == "src") {
                    alu = ALU::SRC_INC;
                }
                else {
                    cerr << "Error: unknown INC subtype '" << tokens[1] << "' at line " << origLineNumbers[i] << endl;
                    continue;
                }

                int idx = 2;
                for (; idx < tokens.size() && tokens[idx] != "from"; idx++) {
                    if (tokens[idx] == "pc") dest_pc = DEST::TRUE;
                    else if (tokens[idx] == "mbr") dest_mbr = DEST::TRUE;
                    else if (tokens[idx] == "out") dest_out = DEST::TRUE;
                    else if (tokens[idx] == "b") dest_b = DEST::TRUE;
                    else if (tokens[idx] == "a") dest_a = DEST::TRUE;
                    else cerr << "Error: unknown destination '" << tokens[idx] << "' at line " << origLineNumbers[i] << endl;
                }

                if (alu == ALU::SRC_INC && idx < tokens.size() && tokens[idx] == "from") {
                    if (tokens[idx] == "bus0") src = SRC::B;
                    else if (tokens[idx] == "kb") src = SRC::KB;
                    else if (tokens[idx] == "pc") src = SRC::PC;
                    else if (tokens[idx] == "bus3") src = SRC::MBR;
                    else cerr << "Error: unknown source '" << tokens[idx] << "' at line " << origLineNumbers[i] << endl;
                }
            }

            else if (op == "add") {
                alu = ALU::ADD;
                for (int idx = 1; idx < tokens.size(); idx++) {
                    if (tokens[idx] == "pc") dest_pc = DEST::TRUE;
                    else if (tokens[idx] == "mbr") dest_mbr = DEST::TRUE;
                    else if (tokens[idx] == "out") dest_out = DEST::TRUE;
                    else if (tokens[idx] == "b") dest_b = DEST::TRUE;
                    else if (tokens[idx] == "a") dest_a = DEST::TRUE;
                    else cerr << "Error: unknown destination '" << tokens[idx] << "' at line " << origLineNumbers[i] << endl;
                }
            }

            else if (op == "sub") {
                alu = ALU::SUB;
                for (int idx = 1; idx < tokens.size(); idx++) {
                    if (tokens[idx] == "pc") dest_pc = DEST::TRUE;
                    else if (tokens[idx] == "mbr") dest_mbr = DEST::TRUE;
                    else if (tokens[idx] == "out") dest_out = DEST::TRUE;
                    else if (tokens[idx] == "b") dest_b = DEST::TRUE;
                    else if (tokens[idx] == "a") dest_a = DEST::TRUE;
                    else cerr << "Error: unknown destination '" << tokens[idx] << "' at line " << origLineNumbers[i] << endl;
                }
            }

            else if (op == "and") {
                alu = ALU::AND;
                for (int idx = 1; idx < tokens.size(); idx++) {
                    if (tokens[idx] == "pc") dest_pc = DEST::TRUE;
                    else if (tokens[idx] == "mbr") dest_mbr = DEST::TRUE;
                    else if (tokens[idx] == "out") dest_out = DEST::TRUE;
                    else if (tokens[idx] == "b") dest_b = DEST::TRUE;
                    else if (tokens[idx] == "a") dest_a = DEST::TRUE;
                    else cerr << "Error: unknown destination '" << tokens[idx] << "' at line " << origLineNumbers[i] << endl;
                }
            }

            else if (op == "or") {
                alu = ALU::OR;
                for (int idx = 1; idx < tokens.size(); idx++) {
                    if (tokens[idx] == "pc") dest_pc = DEST::TRUE;
                    else if (tokens[idx] == "mbr") dest_mbr = DEST::TRUE;
                    else if (tokens[idx] == "out") dest_out = DEST::TRUE;
                    else if (tokens[idx] == "b") dest_b = DEST::TRUE;
                    else if (tokens[idx] == "a") dest_a = DEST::TRUE;
                    else cerr << "Error: unknown destination '" << tokens[idx] << "' at line " << origLineNumbers[i] << endl;
                }
            }

            else {
                cerr << "Error: unknown instruction '" << op << "' at line " << origLineNumbers[i] << endl;
                continue;
            }
        }

        int cmd = 0;
        cmd |= (nextAddr & 0b11111) << 11;
        if (jump == JMP::TRUE) cmd |= (1 << 10);
        cmd |= ((int)alu & 0b111) << 7;
        if ((int)dest_pc) cmd |= (1 << 6);
        if ((int)dest_mbr) cmd |= (1 << 5);
        if ((int)dest_out) cmd |= (1 << 4);
        if ((int)dest_b) cmd |= (1 << 3);
        if ((int)dest_a) cmd |= (1 << 2);
        cmd |= ((int)src & 0b11); // << 0

        microcommands[i] = cmd;
    }

    ofstream outfile(WRITE_PATH);
    if (outfile.is_open()) {
        outfile << "v2.0 raw\n";
        for (int i = 0; i < numInstr; i++) {
            outfile << hex << microcommands[i] << ' ';
        }
        outfile.close();
        cout << "\nWrote microcommand memory to " << WRITE_PATH << endl;
    }
    else {
        cerr << "Error opening file " << WRITE_PATH << " for writing" << endl;
    }

    return 0;
}