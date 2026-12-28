#pragma once

using Byte = unsigned char;

struct Header {                 // every message starts with these 11 bytes
    char type;
    Byte stock[2];              // the stock's number for today
    Byte tracking[2];
    Byte time[6];               // nanoseconds since midnight
};

struct StockInfo {              // 'R': says which number belongs to which stock
    Header h;
    char name[8];               // "AAPL    ", filled up with spaces
    Byte other[20];             // details we don't need
};
static_assert(sizeof(StockInfo) == 39);

struct AddOrder {               // 'A', and 'F' which has 4 more bytes we don't need
    Header h;
    Byte id[8];
    char side;                  // 'B' or 'S'
    Byte shares[4];
    char name[8];
    Byte price[4];              // in 1/10000 of a dollar
};
static_assert(sizeof(AddOrder) == 36);

struct Executed {               // 'E', and 'C' which has 5 more bytes we don't need
    Header h;
    Byte id[8];
    Byte shares[4];
    Byte match[8];
};
static_assert(sizeof(Executed) == 31);

struct Cancel {                 // 'X': only some of the shares are cancelled
    Header h;
    Byte id[8];
    Byte shares[4];
};
static_assert(sizeof(Cancel) == 23);

struct Delete {                 // 'D': the whole order is cancelled
    Header h;
    Byte id[8];
};
static_assert(sizeof(Delete) == 19);

struct Replace {                // 'U': new id, new price, new size
    Header h;
    Byte oldId[8];
    Byte newId[8];
    Byte shares[4];
    Byte price[4];
};
static_assert(sizeof(Replace) == 35);
