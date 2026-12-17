#include "account.h"
#include <fstream>
#include <sstream>
#include <string>
#include <cstring>
#include <random>

Account accounts[MAX_ACCOUNTS];
int accountCount = 0;

// =====================================================
// SHA-256 (FIPS 180-4)
// The message is padded to a multiple of 64 bytes; each 64-byte block is
// expanded to 64 words and mixed into the 8-word state in 64 rounds.
// =====================================================
static const unsigned int K[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
};

static unsigned int Rotr(unsigned int x, int n) { return (x >> n) | (x << (32 - n)); }

static void Sha256Block(unsigned int h[8], const unsigned char block[64])
{
    unsigned int w[64];
    for (int i = 0; i < 16; i++)
        w[i] = ((unsigned int)block[i * 4] << 24) | ((unsigned int)block[i * 4 + 1] << 16) |
               ((unsigned int)block[i * 4 + 2] << 8) | (unsigned int)block[i * 4 + 3];
    for (int i = 16; i < 64; i++) {
        unsigned int s0 = Rotr(w[i - 15], 7) ^ Rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
        unsigned int s1 = Rotr(w[i - 2], 17) ^ Rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    unsigned int a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
    for (int i = 0; i < 64; i++) {
        unsigned int S1 = Rotr(e, 6) ^ Rotr(e, 11) ^ Rotr(e, 25);
        unsigned int ch = (e & f) ^ (~e & g);
        unsigned int t1 = hh + S1 + ch + K[i] + w[i];
        unsigned int S0 = Rotr(a, 2) ^ Rotr(a, 13) ^ Rotr(a, 22);
        unsigned int maj = (a & b) ^ (a & c) ^ (b & c);
        unsigned int t2 = S0 + maj;
        hh = g; g = f; f = e; e = d + t1;
        d = c; c = b; b = a; a = t1 + t2;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d;
    h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
}

void Sha256(const unsigned char* data, int length, unsigned char digest[32])
{
    unsigned int h[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                          0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
    unsigned char block[64];
    int done = 0;
    while (length - done >= 64) {                 // full blocks
        Sha256Block(h, data + done);
        done += 64;
    }
    // padding: the rest, a 1 bit, zeros, then the length in bits (8 bytes)
    int rest = length - done;
    memset(block, 0, 64);
    memcpy(block, data + done, rest);
    block[rest] = 0x80;
    if (rest >= 56) {                             // no room for the length: one more block
        Sha256Block(h, block);
        memset(block, 0, 64);
    }
    unsigned long long bits = (unsigned long long)length * 8;
    for (int i = 0; i < 8; i++) block[63 - i] = (unsigned char)(bits >> (8 * i));
    Sha256Block(h, block);

    for (int i = 0; i < 8; i++) {
        digest[i * 4]     = (unsigned char)(h[i] >> 24);
        digest[i * 4 + 1] = (unsigned char)(h[i] >> 16);
        digest[i * 4 + 2] = (unsigned char)(h[i] >> 8);
        digest[i * 4 + 3] = (unsigned char)(h[i]);
    }
}

// copy text safely (always ends with '\0')
static void CopyText(char* dst, int size, const char* src)
{
    int i = 0;
    for (; i < size - 1 && src[i] != '\0'; i++) dst[i] = src[i];
    dst[i] = '\0';
}

static void ToHex(const unsigned char* bytes, int n, char* out)
{
    const char* digits = "0123456789abcdef";
    for (int i = 0; i < n; i++) {
        out[i * 2] = digits[bytes[i] >> 4];
        out[i * 2 + 1] = digits[bytes[i] & 15];
    }
    out[n * 2] = '\0';
}

// hash = SHA-256(salt + password), then HASH_ROUNDS times hash = SHA-256(hash + salt + password)
void HashPassword(const char* saltHex, const char* password, char outHex[65])
{
    std::string sp = std::string(saltHex) + password;
    unsigned char digest[32];
    Sha256((const unsigned char*)sp.c_str(), (int)sp.size(), digest);
    std::string buf(32 + sp.size(), '\0');
    for (int r = 1; r < HASH_ROUNDS; r++) {
        memcpy(&buf[0], digest, 32);
        memcpy(&buf[32], sp.c_str(), sp.size());
        Sha256((const unsigned char*)buf.data(), (int)buf.size(), digest);
    }
    ToHex(digest, 32, outHex);
}

// =====================================================
// accounts
// =====================================================
static bool ValidName(const char* name)
{
    int n = (int)strlen(name);
    if (n < MIN_NAME || n > MAX_NAME) return false;
    for (int i = 0; i < n; i++) {
        char c = name[i];
        bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
        if (!ok) return false;
    }
    return true;
}

static bool ValidPassword(const char* pw)
{
    int n = (int)strlen(pw);
    if (n < MIN_PASSWORD || n > MAX_PASSWORD) return false;
    for (int i = 0; i < n; i++)
        if (pw[i] <= ' ' || pw[i] > '~') return false;   // visible ASCII, no spaces
    return true;
}

// names are compared without upper/lower case: "Amy" and "amy" are the same account
static bool SameName(const char* a, const char* b)
{
    for (; *a && *b; a++, b++) {
        char x = (*a >= 'A' && *a <= 'Z') ? *a + 32 : *a;
        char y = (*b >= 'A' && *b <= 'Z') ? *b + 32 : *b;
        if (x != y) return false;
    }
    return *a == *b;
}

int FindAccount(const char* name)
{
    for (int i = 0; i < accountCount; i++)
        if (SameName(accounts[i].name, name)) return i;
    return -1;
}

int CreateAccount(const char* name, const char* password, int* index)
{
    if (!ValidName(name)) return ACC_BAD_NAME;
    if (FindAccount(name) >= 0) return ACC_NAME_TAKEN;
    if (!ValidPassword(password)) return ACC_BAD_PASSWORD;
    if (accountCount >= MAX_ACCOUNTS) return ACC_FULL;

    Account* a = &accounts[accountCount];
    memset(a, 0, sizeof(Account));
    CopyText(a->name, sizeof(a->name), name);

    // a new random salt for every account (random_device uses the system's random source)
    std::random_device rd;
    unsigned char salt[SALT_BYTES];
    for (int i = 0; i < SALT_BYTES; i++) salt[i] = (unsigned char)(rd() & 0xff);
    ToHex(salt, SALT_BYTES, a->salt);
    HashPassword(a->salt, password, a->hash);

    *index = accountCount;
    accountCount++;
    return ACC_OK;
}

int LogIn(const char* name, const char* password)
{
    if ((int)strlen(password) > MAX_PASSWORD) return -1;
    int i = FindAccount(name);
    if (i < 0) return -1;
    char hash[65];
    HashPassword(accounts[i].salt, password, hash);
    return (strcmp(hash, accounts[i].hash) == 0) ? i : -1;
}

bool UpdateBest(int index, int level, float time)
{
    if (index < 0 || index >= accountCount || level < 0 || level >= MAX_LEVELS) return false;
    float* b = &accounts[index].best[level];
    if (*b == 0 || time < *b) { *b = time; return true; }
    return false;
}

// accounts.dat: one line per account
// ACCOUNT name salt hash best0 best1
bool SaveAccounts(const char* filename)
{
    std::ofstream fout(filename);
    if (!fout) return false;
    for (int i = 0; i < accountCount; i++) {
        fout << "ACCOUNT " << accounts[i].name << ' ' << accounts[i].salt << ' ' << accounts[i].hash;
        for (int k = 0; k < MAX_LEVELS; k++) fout << ' ' << accounts[i].best[k];
        fout << '\n';
    }
    return true;
}

bool LoadAccounts(const char* filename)
{
    accountCount = 0;
    std::ifstream fin(filename);
    if (!fin) return false;                      // no accounts yet
    std::string line;
    while (std::getline(fin, line) && accountCount < MAX_ACCOUNTS) {
        std::istringstream ss(line);
        std::string word, name, salt, hash;
        ss >> word >> name >> salt >> hash;
        if (word != "ACCOUNT" || !ValidName(name.c_str()) ||
            salt.size() != SALT_BYTES * 2 || hash.size() != 64) continue;   // broken line
        Account* a = &accounts[accountCount];
        memset(a, 0, sizeof(Account));
        CopyText(a->name, sizeof(a->name), name.c_str());
        CopyText(a->salt, sizeof(a->salt), salt.c_str());
        CopyText(a->hash, sizeof(a->hash), hash.c_str());
        for (int k = 0; k < MAX_LEVELS; k++) {
            float t = 0;
            ss >> t;
            a->best[k] = (t > 0) ? t : 0;
        }
        accountCount++;
    }
    return true;
}

// insertion sort of the accounts that have a time, fastest first
int BuildRanking(int level, int order[], int maxCount)
{
    int n = 0;
    for (int i = 0; i < accountCount; i++) {
        float t = accounts[i].best[level];
        if (t <= 0) continue;
        int pos = n;
        while (pos > 0 && accounts[order[pos - 1]].best[level] > t) {
            if (pos < maxCount) order[pos] = order[pos - 1];
            pos--;
        }
        if (pos < maxCount) order[pos] = i;
        if (n < maxCount) n++;
    }
    return n;
}

int RankOf(int index, int level)
{
    if (index < 0 || index >= accountCount) return 0;
    float t = accounts[index].best[level];
    if (t <= 0) return 0;
    int rank = 1;
    for (int i = 0; i < accountCount; i++)
        if (i != index && accounts[i].best[level] > 0 && accounts[i].best[level] < t) rank++;
    return rank;
}
