/*

  Instruction Set Simulator (ISS)
  Shows instruction sequences for an arithmetic expression
  Formats : 3-Address | 2-Address | 1-Address | 0-Address
  Operands: Variables A-Z  |  Operators: + - * / ( )
 ============================================================
*/
#include <iostream>
#include <string>
#include <vector>
#include <stdexcept>
#include <iomanip>
using namespace std;

// ─────────────────────────────────────────────────────────────
//  Utility
// ─────────────────────────────────────────────────────────────
void bar(char c='=', int w=60){ cout << string(w,c) << "\n"; }

void header(const string& t){
    bar(); int p=(58-(int)t.size())/2;
    cout<<"| "<<string(p,' ')<<t<<string(57-p-(int)t.size(),' ')<<" |\n"; bar();
}

void section(const string& t){ cout<<"\n"; bar('-'); cout<<"  >> "<<t<<"\n"; bar('-'); }

string mn(char op){
    if(op=='+') return "ADD";
    if(op=='-') return "SUB";
    if(op=='*') return "MUL";
    return "DIV";
}

// ─────────────────────────────────────────────────────────────
//  Token class
// ─────────────────────────────────────────────────────────────
enum TKind { T_VAR, T_OP, T_LP, T_RP, T_EOF };

class Token {
public:
    TKind kind;
    char  ch;

    Token(TKind k, char c) : kind(k), ch(c) {}

    bool isOp(char c) const { return kind == T_OP && ch == c; }
    bool isAddSub()   const { return kind == T_OP && (ch=='+' || ch=='-'); }
    bool isMulDiv()   const { return kind == T_OP && (ch=='*' || ch=='/'); }
};

// ─────────────────────────────────────────────────────────────
//  Lexer class
// ─────────────────────────────────────────────────────────────
class Lexer {
private:
    string   src;
    int      pos;

public:
    explicit Lexer(const string& input) : src(input), pos(0) {}

    vector<Token> tokenize() {
        vector<Token> tokens;
        while (pos < (int)src.size()) {
            char c = src[pos];
            if (c == ' ')  { pos++; continue; }
            if (isalpha(c)){ tokens.emplace_back(T_VAR, (char)toupper(c)); pos++; }
            else if (c=='+'||c=='-'||c=='*'||c=='/')
                           { tokens.emplace_back(T_OP,  c); pos++; }
            else if (c=='('){ tokens.emplace_back(T_LP, '('); pos++; }
            else if (c==')'){ tokens.emplace_back(T_RP, ')'); pos++; }
            else throw runtime_error(string("Unknown character: ") + c);
        }
        tokens.emplace_back(T_EOF, 0);
        return tokens;
    }
};

// ─────────────────────────────────────────────────────────────
//  AST Node class
// ─────────────────────────────────────────────────────────────
class ASTNode {
public:
    bool    isLeaf;
    char    var;      // used when isLeaf = true
    char    op;       // used when isLeaf = false
    ASTNode* left;
    ASTNode* right;

    // Constructor for leaf (variable)
    ASTNode(char v)
        : isLeaf(true), var(v), op(0), left(nullptr), right(nullptr) {}

    // Constructor for binary operation
    ASTNode(char oper, ASTNode* l, ASTNode* r)
        : isLeaf(false), var(0), op(oper), left(l), right(r) {}

    ~ASTNode(){
        delete left;
        delete right;
    }
};

// ─────────────────────────────────────────────────────────────
//  Parser class  (Recursive Descent)
// ─────────────────────────────────────────────────────────────
class Parser {
private:
    vector<Token> tokens;
    int           pos;

    Token peek() { return tokens[pos]; }
    Token eat()  { return tokens[pos++]; }

    ASTNode* expr() {
        ASTNode* node = term();
        while (peek().isAddSub()) {
            char op = eat().ch;
            node = new ASTNode(op, node, term());
        }
        return node;
    }

    ASTNode* term() {
        ASTNode* node = factor();
        while (peek().isMulDiv()) {
            char op = eat().ch;
            node = new ASTNode(op, node, factor());
        }
        return node;
    }

    ASTNode* factor() {
        Token t = peek();
        if (t.kind == T_LP) {
            eat();
            ASTNode* node = expr();
            if (peek().kind != T_RP) throw runtime_error("Missing ')'");
            eat();
            return node;
        }
        if (t.kind == T_VAR) { eat(); return new ASTNode(t.ch); }
        throw runtime_error("Expected variable or '('");
    }

public:
    explicit Parser(const vector<Token>& toks) : tokens(toks), pos(0) {}

    ASTNode* parse() {
        ASTNode* root = expr();
        if (peek().kind != T_EOF) throw runtime_error("Unexpected token after expression");
        return root;
    }
};

// ─────────────────────────────────────────────────────────────
//  Base CodeGenerator class
// ─────────────────────────────────────────────────────────────
class CodeGenerator {
protected:
    int tempCount;

    string newTemp() { return "T" + to_string(++tempCount); }

public:
    CodeGenerator() : tempCount(0) {}
    virtual ~CodeGenerator() = default;
    virtual void generate(ASTNode* node) = 0;
};

// ─────────────────────────────────────────────────────────────
//  ThreeAddressGen  :  OP  Ti, src1, src2
// ─────────────────────────────────────────────────────────────
class ThreeAddressGen : public CodeGenerator {
private:
    string gen(ASTNode* n) {
        if (n->isLeaf) return string(1, n->var);
        string l = gen(n->left);
        string r = gen(n->right);
        string d = newTemp();
        cout << "  " << left << setw(6) << mn(n->op)
             << setw(5) << d << ", "
             << setw(5) << l << ", " << r << "\n";
        return d;
    }

public:
    void generate(ASTNode* node) override {
        cout << "\n  " << left << setw(8) << "Instr"
             << setw(7) << "Dest" << setw(7) << "Src1" << "Src2\n";
        cout << "  " << string(35, '-') << "\n";
        gen(node);
    }
};

// ─────────────────────────────────────────────────────────────
//  TwoAddressGen  :  MOV Ti, src  then  OP Ti, src2
// ─────────────────────────────────────────────────────────────
class TwoAddressGen : public CodeGenerator {
private:
    string gen(ASTNode* n) {
        if (n->isLeaf) return string(1, n->var);
        string l = gen(n->left);
        string r = gen(n->right);
        string d = newTemp();
        cout << "  " << left << setw(6) << "MOV" << setw(5) << d << ", " << l << "\n";
        cout << "  " << left << setw(6) << mn(n->op) << setw(5) << d << ", " << r << "\n";
        return d;
    }

public:
    void generate(ASTNode* node) override {
        cout << "\n  " << left << setw(8) << "Instr"
             << setw(7) << "Dest" << "Src\n";
        cout << "  " << string(28, '-') << "\n";
        gen(node);
    }
};

// ─────────────────────────────────────────────────────────────
//  OneAddressGen  :  LOAD / OP / STORE  (Accumulator)
// ─────────────────────────────────────────────────────────────
class OneAddressGen : public CodeGenerator {
private:
    void gen(ASTNode* n) {
        if (n->isLeaf) {
            cout << "  LOAD    " << n->var << "\n";
            return;
        }
        string rt = newTemp();
        gen(n->right);
        cout << "  STORE   " << rt << "\n";
        gen(n->left);
        cout << "  " << left << setw(8) << mn(n->op) << rt << "\n";
    }

public:
    void generate(ASTNode* node) override {
        cout << "\n  " << left << setw(10) << "Instr" << "Operand\n";
        cout << "  " << string(22, '-') << "\n";
        gen(node);
    }
};

// ─────────────────────────────────────────────────────────────
//  ZeroAddressGen  :  PUSH / OP  (Stack Machine)
// ─────────────────────────────────────────────────────────────
class ZeroAddressGen : public CodeGenerator {
private:
    void gen(ASTNode* n) {
        if (n->isLeaf) {
            cout << "  PUSH    " << n->var << "\n";
            return;
        }
        gen(n->left);
        gen(n->right);
        cout << "  " << mn(n->op) << "\n";
    }

public:
    void generate(ASTNode* node) override {
        cout << "\n  " << left << setw(10) << "Instr" << "Operand\n";
        cout << "  " << string(22, '-') << "\n";
        gen(node);
    }
};

// ─────────────────────────────────────────────────────────────
//  Instruction counter (no output)
// ─────────────────────────────────────────────────────────────
class InstrCounter {
public:
    static int count3(ASTNode* n){ if(n->isLeaf)return 0; return count3(n->left)+count3(n->right)+1; }
    static int count2(ASTNode* n){ if(n->isLeaf)return 0; return count2(n->left)+count2(n->right)+2; }
    static int count1(ASTNode* n){ if(n->isLeaf)return 1; return count1(n->left)+count1(n->right)+2; }
    static int count0(ASTNode* n){ if(n->isLeaf)return 1; return count0(n->left)+count0(n->right)+1; }

    static void compare(ASTNode* ast){
        int arr[4] = { count3(ast), count2(ast), count1(ast), count0(ast) };
        const char* names[4] = {
            "3-Address (RISC)", "2-Address (x86)",
            "1-Address (Acc)", "0-Address (Stack)"
        };
        int mx = 0;
        for (int x : arr) if (x > mx) mx = x;

        section("Instruction Count Comparison");
        cout << "\n";
        for (int i = 0; i < 4; i++) {
            int b = (int)((double)arr[i] / mx * 25);
            cout << "  " << left  << setw(18) << names[i]
                 << "  " << right << setw(3)  << arr[i]
                 << " instr  " << string(b, '#') << "\n";
        }
        int mi = 0;
        for (int i = 1; i < 4; i++) if (arr[i] < arr[mi]) mi = i;
        cout << "\n  Most compact : " << names[mi]
             << " (" << arr[mi] << " instructions)\n";
    }
};

// ─────────────────────────────────────────────────────────────
//  Simulator  —  orchestrates everything
// ─────────────────────────────────────────────────────────────
class Simulator {
public:
    void run() {
        header("ISS -- Instruction Set Simulator");
        cout << "  Operators : + - * / ( )\n";
        cout << "  Operands  : Variables A-Z\n\n";
        cout << "Enter expression: ";

        string expr;
        getline(cin, expr);

        ASTNode* ast = nullptr;
        try {
            Lexer  lexer(expr);
            Parser parser(lexer.tokenize());
            ast = parser.parse();
        } catch (exception& e) {
            cout << "\nParse Error: " << e.what() << "\n";
            return;
        }

        cout << "\n  Expression : " << expr << "\n";

        section("3-ADDRESS  |  OP  Ti, src1, src2");
        { ThreeAddressGen g; g.generate(ast); }

        section("2-ADDRESS  |  MOV Ti, src  /  OP Ti, src");
        { TwoAddressGen g; g.generate(ast); }

        section("1-ADDRESS  |  LOAD / OP / STORE  (Accumulator)");
        { OneAddressGen g; g.generate(ast); }

        section("0-ADDRESS  |  PUSH / OP  (Stack Machine)");
        { ZeroAddressGen g; g.generate(ast); }

        InstrCounter::compare(ast);

        cout << "\n"; bar();
        delete ast;
    }
};

// ─────────────────────────────────────────────────────────────
//  Main
// ─────────────────────────────────────────────────────────────
int main() {
    Simulator sim;
    sim.run();
    return 0;
}
