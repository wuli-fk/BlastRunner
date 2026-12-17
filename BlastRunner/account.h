#pragma once
// account module: create accounts, log in, best times for the ranking
#include "level.h"   // MAX_LEVELS

const int MAX_ACCOUNTS = 100;
const int MIN_NAME = 3, MAX_NAME = 12;          // letters, digits and _
const int MIN_PASSWORD = 4, MAX_PASSWORD = 20;  // visible ASCII characters
const int SALT_BYTES = 16;
const int HASH_ROUNDS = 5000;                   // hashing many times makes guessing slow

struct Account {
    char name[MAX_NAME + 1];
    char salt[SALT_BYTES * 2 + 1];   // hex text
    char hash[64 + 1];               // SHA-256 of salt + password, hex text
    float best[MAX_LEVELS];          // best clear time of each level, 0 = not cleared
};

// results of CreateAccount
enum { ACC_OK = 0, ACC_BAD_NAME, ACC_NAME_TAKEN, ACC_BAD_PASSWORD, ACC_FULL };

extern Account accounts[MAX_ACCOUNTS];
extern int accountCount;

bool LoadAccounts(const char* filename);
bool SaveAccounts(const char* filename);
int FindAccount(const char* name);                               // index, or -1
int CreateAccount(const char* name, const char* password, int* index);
int LogIn(const char* name, const char* password);               // index, or -1
bool UpdateBest(int index, int level, float time);               // true if it is a new best

// ranking: account indexes sorted by best time of a level (insertion sort); returns how many
int BuildRanking(int level, int order[], int maxCount);
int RankOf(int index, int level);                                // 1 = first, 0 = no time

// SHA-256 (FIPS 180-4), written by us
void Sha256(const unsigned char* data, int length, unsigned char digest[32]);
void HashPassword(const char* saltHex, const char* password, char outHex[65]);
