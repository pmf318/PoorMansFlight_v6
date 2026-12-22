//
//  This file is part of PMF (Poor Man's Flight), see README.PMF for details
//  Author: Gregor Leipelt (gregor@leipelt.de)  (C) G. Leipelt 
//



#ifndef _GSTUFF_
#include <gstuff.hpp>
#endif

#ifndef MAKE_VC
#include <limits.h>
#include <unistd.h>
#include <sys/time.h>
#else
#include <windows.h>
#include <iostream>
#endif

//EXEC INCs
#include <cstdio>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <array>

#include "iobserver.hpp"
#include "debugObserver.hpp"

#include <time.h>
#include <fstream>

//GString encKey = "2pBLW3pzh$3_336PfFY=Jmym-RGrNsfn";
GString encKey = "Abcdabcdabciabcdabcd";

static time_t someTime;

//static const char* B64chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static const int B64index[256] =
{
    0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
    0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
    0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  62, 63, 62, 62, 63,
    52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 0,  0,  0,  0,  0,  0,
    0,  0,  1,  2,  3,  4,  5,  6,  7,  8,  9,  10, 11, 12, 13, 14,
    15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 0,  0,  0,  0,  63,
    0,  26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40,
    41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51
};


static const std::string base64_chars =
             "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
             "abcdefghijklmnopqrstuvwxyz"
             "0123456789+/";

static inline bool is_base64(unsigned char c)
{
    return (isalnum(c) || (c == '+') || (c == '/')|| (c == '\n'));
}


GString GStuff::breakLongLine(GString txt, int maxLen)
{
    if( txt.length() == 0 ) return txt;

    if( (int)txt.length() < maxLen )
    {
        return txt +"\n";
    }
    int pos, count;
    pos = count = 0;
    for(int  i = 1; i <= (int)txt.length(); ++i )
    {
        count++;
        if( txt[i] == ' ' || txt[i] == ',' || txt[i] == '>') pos = i;
        if( count >= maxLen && pos > 0 )
        {
            txt = txt.insert((char*)"\n", pos+1);
            count = 0;
        }
    }
    return txt+"\n";
}

GString GStuff::format(GString in, signed long maxLng, char cut)
{
    signed long pos;
    GString out, tmp, sep;
    if( in.length() <= maxLng ) return in;
    while (in.length() > maxLng )
    {
        pos = maxLng;
        sep = "-";
        if( in.occurrencesOf(cut) > 0 )
        {
            pos = in.subString(1, maxLng).lastIndexOf(cut);
            //pos can be 0, we're checking the subString, which might not contain blank
            if( pos > maxLng || pos == 0) pos = maxLng;
            else sep = "";
        }
        tmp = in.subString(1, pos)+sep+"\n";
        in.remove(1, pos);
        out += tmp;
    }
    out += in;
    return out;
}

GString GStuff::formatPath(GString path)
{
#if defined(MAKE_VC) || defined (__MINGW32__)
    path = path.change("/", "\\");
#else
    path = path.change("\\", "/");
#endif
    return path;
}
int GStuff::shred(GString in, signed long maxLng, char cut1, char cut2)
{
    lineSeq.removeAll();

    signed long pos;
    GString tmp, sep;
    if( in.length() <= maxLng ) return in;
    while (in.length() > maxLng )
    {
        pos = maxLng;
        sep = "-";
        if( in.occurrencesOf(cut1) > 0 || in.occurrencesOf(cut2) > 0)
        {
            pos = in.subString(1, maxLng).lastIndexOf(cut1);
            //pos can be 0, we're checking the subString, which might not contain cut1
            if( pos > maxLng || pos == 0) //No luck.
            {
                pos = in.subString(1, maxLng).lastIndexOf(cut2);
                if( pos > maxLng || pos == 0) pos = maxLng;
                else sep = " ";
            }
            else sep = " ";
        }
        tmp = in.subString(1, pos)+sep;
        in.remove(1, pos);
        lineSeq.add(tmp);
    }
    lineSeq.add(in);
    return 0;

}

void GStuff::splitStringDelFormat(GString in, GSeq<GString> *outSeq)
{
    int inApo = 0;
    char apo= '\"';
    GString part;
    for( int i = 1; i<= (int)in.length(); ++i )
    {
        part += in[i];
        if( in[i] == apo ) inApo = inApo ? 0 : 1;
        //printf("in[%i]: %s, inApo: %i\n", i,(char*) GString(in[i]), inApo);
        if( inApo ) continue;
        if( in[i] == ',' || i == (int)in.length() )
        {
            outSeq->add(part.stripTrailing(','));
            //printf("Adding part: %s\n", (char*) part);
            part = "";
        }
    }

}

void GStuff::splitString(GString in, char del, GSeq<GString> *outSeq)
{
    char *ptr;
    char *delimiter = new char[1];
    delimiter[0] = del;
	
	
#ifdef MAKE_VC	
	char* next_token;
	ptr = strtok_s(in, delimiter, &next_token);
    while(ptr != NULL)
    {
        outSeq->add(ptr);
		ptr = strtok_s(NULL, delimiter, &next_token);
    }	
#else
    ptr = strtok(in, delimiter);
    while(ptr != NULL)
    {
        outSeq->add(ptr);
        ptr = strtok(NULL, delimiter);
    }
    delete[] delimiter;
#endif	
}

int GStuff::lineCount()
{
    return lineSeq.numberOfElements();
}

GString GStuff::getLine(signed long i)
{
    if( i < 1 ) i = 1;
    if( i > (signed long)lineSeq.numberOfElements() ) return "";
    return lineSeq.elementAtPosition(i);
}
void GStuff::dormez(int seconds)
{
#ifdef MAKE_VC
    Sleep(seconds);
#else
    usleep(seconds*1000);
    /*
   struct timespec timeOut,remains;

   timeOut.tv_sec = 0;//seconds;
   timeOut.tv_nsec = seconds*1000000000;
   nanosleep(&timeOut, &remains);
   */
#endif

}
void GStuff::sendMsg(GString msg)
{
    DebugMessenger* msngr = new DebugMessenger();
    IObserver* debObs = new DebugObserver(msngr,"A");
    msngr->attach(debObs);
    msngr->setData(msg);
    msngr->notify();

    msngr->detach(debObs);
    delete msngr;
}
void GStuff::startStopwatch()
{
    someTime = time(0);
}
int GStuff::getStopwatch()
{
    struct tm  start, stop;
    time_t now = time(0);
    start = *localtime(&someTime);
    stop  = *localtime(&now);
    //Ret as string: http://en.cppreference.com/w/cpp/chrono/c/strftime
    //strftime(buf, sizeof(buf), "%Y-%m-%d.%X", &tstruct);
    int seconds = difftime(now, someTime);
    return seconds;
}

GString GStuff::fileFromPath(GString fullPath)
{
    if( fullPath.occurrencesOf("\\")) return fullPath.subString(fullPath.lastIndexOf("\\")+1, fullPath.length()).strip();
    else if( fullPath.occurrencesOf("/")) return fullPath.subString(fullPath.lastIndexOf("/")+1, fullPath.length()).strip();
    return fullPath;
}

GString GStuff::pathFromFullPath(GString fullPath)
{
    if( fullPath.occurrencesOf("\\")) return fullPath.subString(1, fullPath.lastIndexOf("\\")).strip();
    else if( fullPath.occurrencesOf("/")) return fullPath.subString(1, fullPath.lastIndexOf("/")).strip();
    return fullPath;
}

int GStuff::hexToInt(char s[]) {
    int hexdigit, i, inhex, n;
    i=0;

    if(s[i] == '0') {
        ++i;
        if(s[i] == 'x' || s[i] == 'X'){
            ++i;
        }
    }

    n = 0;
    inhex = 1;
    for(; inhex == 1; ++i) {
        if(s[i] >= '0' && s[i] <= '9') hexdigit = s[i] - '0';
        else if(s[i] >= 'a' && s[i] <= 'f') hexdigit = s[i] - 'a' + 10;
        else if(s[i] >= 'A' && s[i] <= 'F') hexdigit = s[i] - 'A' + 10;
        else inhex = 0;

        if(inhex == 1) n = 16 * n + hexdigit;
    }
    return n;
}


/********************************************
* The follwing code (base64_decode) was taken from
* https://en.wikibooks.org/wiki/Algorithm_Implementation/Miscellaneous/Base64#C_2
* and on this page is declared public domain
********************************************/
#define WHITESPACE 64
#define EQUALS     65
#define INVALID    66

static const unsigned char charList[] = {
    66,66,66,66,66,66,66,66,66,66,64,66,66,66,66,66,66,66,66,66,66,66,66,66,66,
    66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,62,66,66,66,63,52,53,
    54,55,56,57,58,59,60,61,66,66,66,65,66,66,66, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9,
    10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,66,66,66,66,66,66,26,27,28,
    29,30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47,48,49,50,51,66,66,
    66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,
    66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,
    66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,
    66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,
    66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,
    66,66,66,66,66,66
};

int GStuff::base64_decode(unsigned char *in, long inLen, unsigned char *out, long *outLen)
{
    unsigned char *end = in + inLen;
    unsigned char iter = 0;
    unsigned int buf = 0;
    long len = 0;

    int pos = 0;

    while (in < end)
    {
        pos++;
        unsigned char c = charList[*in++];
        switch (c)
        {
        case WHITESPACE: continue;   /* skip whitespace */
        case INVALID:    return 11;   /* invalid input, return error */
        case EQUALS:                 /* pad character, end of data */
            in = end;
            continue;
        default:
            buf = buf << 6 | c;
            iter++; // increment the number of iteration
            /* If the buffer is full, split it into bytes */
            if (iter == 4) {
                if ((len += 3) > *outLen) return 21; /* buffer overflow */
                *(out++) = (buf >> 16) & 255;
                *(out++) = (buf >> 8) & 255;
                *(out++) = buf & 255;
                buf = 0; iter = 0;
            }
        }
    }

    if (iter == 3) {
        if ((len += 2) > *outLen) return 2; /* buffer overflow */
        *(out++) = (buf >> 10) & 255;
        *(out++) = (buf >> 2) & 255;
    }
    else if (iter == 2) {
        if (++len > *outLen) return 3; /* buffer overflow */
        *(out++) = (buf >> 4) & 255;
    }
    *outLen = len; /* modify to reflect the actual output size */
    return 0;
}
//UNTESTED!
int GStuff::base64_encode(unsigned char *in, long inLen, unsigned char *out, long *outLen)
{
    unsigned char *end = in + inLen;
    unsigned char iter = 0;
    unsigned int buf = 0;
    long len = 0;

    int pos = 0;

    unsigned char invCharList[sizeof(charList)];
    for ( unsigned long i = 0; i < sizeof(charList); i++)
    {
        invCharList[charList[i]] = i;
    }
    while (in < end)
    {
        pos++;
        unsigned char c = invCharList[*in++];
        switch (c)
        {
        case WHITESPACE: continue;   /* skip whitespace */
        case INVALID:    return 11;   /* invalid input, return error */
        case EQUALS:                 /* pad character, end of data */
            in = end;
            continue;
        default:
            buf = buf << 6 | c;
            iter++; // increment the number of iteration
            /* If the buffer is full, split it into bytes */
            if (iter == 4) {
                if ((len += 3) > *outLen) return 21; /* buffer overflow */
                *(out++) = (buf >> 16) & 255;
                *(out++) = (buf >> 8) & 255;
                *(out++) = buf & 255;
                buf = 0; iter = 0;
            }
        }
    }

    if (iter == 3) {
        if ((len += 2) > *outLen) return 2; /* buffer overflow */
        *(out++) = (buf >> 10) & 255;
        *(out++) = (buf >> 2) & 255;
    }
    else if (iter == 2) {
        if (++len > *outLen) return 3; /* buffer overflow */
        *(out++) = (buf >> 4) & 255;
    }
    *outLen = len; /* modify to reflect the actual output size */
    return 0;
}


GString GStuff::setDbQuotes(GString in)
{
    if(in[1L] == '\"' && in[in.length()] == '\"') return in;
    return "\""+in+"\"";
}

GString GStuff::wrap(GString in)
{
    return "\""+in+"\"";
}

GString GStuff::changeToXml(GString in)
{
    in = in.change("&", "&amp;");
    in = in.change("\"", "&quot;").change("<", "&lt;").change(">", "&gt;").change("'", "&apos;").change("/", "&#47;");
            //.change("(", "&#40;").change(")", "&#41;");
    return in;
}

GString GStuff::changeFromXml(GString in)
{
    in = in.change("&amp;", "&");
    in = in.change("&quot;", "\"").change("&lt;", "<").change("&gt;", ">").change("&apos;", "'").change("&#47;", "/");
            //.change("&#40;", "(").change("&#41;", ")");
    return in;
}


GString GStuff::decorateTabName(GString in)
{
    if( !in.length() || in.occurrencesOf(".") == 0 ) return in;
    in = in.removeAll('\"');
    in = in.change(".", "\".\"");
    return "\"" + in + "\"";
}

void GStuff::xorEncrypt(GString key, GString& txt, int txtLen)
{
    int i;
    int keyLength = key.length();
    for( i = 1 ; i <= txtLen ; i++ )
    {
        txt[i] = txt[i]^key[i%keyLength];
    }
}

GString GStuff::encryptDecrypt(GString toEncrypt) {
    char key[10] = {'p', 'm', 'f', 'w', 'e', 'a', 'k', 'e', 'n', 'c'};
    GString out = toEncrypt;
    for (signed long i = 1; i <= toEncrypt.length(); i++)
    {
        out[i] = toEncrypt[i] ^ key[(i-1) % (sizeof(key) / sizeof(char))];
    }
    return out;
}

void GStuff::xorEncrypt(char *data, int data_len)
{
    int keyLen = 10;
    char key[10] = {'p', 'm', 'f', 'w', 'e', 'a', 'k', 'e', 'n', 'c'};
    for (int i = 0; i < data_len; i++)
    {
        data[i] ^= key[ i % keyLen ];
    }
}

//unsigned char* GStuff::encryptDecrypt(unsigned char* toEncrypt) {
//    char key[10] = {'p', 'm', 'f', 'w', 'e', 'a', 'k', 'e', 'n', 'c'};
//    GString out = toEncrypt;
//    for (int i = 1; i <= toEncrypt.length(); i++)
//    {
//        out[i] = toEncrypt[i] ^ key[(i-1) % (sizeof(key) / sizeof(char))];
//    }
//    return out;
//}


GString GStuff::encryptToBase64(GString in)
{
    if( !in.length() ) return in;
    char* data = new char[in.length()+1];
    //strncpy(data, (char*) in, in.length());
	GString::GStrncpy(data, (char*) in, in.length());
    GStuff::xorEncrypt(data, in.length());
    GString out = GStuff::base64_encode((unsigned char*) data, in.length());
    delete [] data;
    return out;
}

GString GStuff::decryptFromBase64(GString in)
{
    unsigned char* data = new unsigned char[in.length()+1];
    long outLen = in.length();
    GStuff::base64_decode((unsigned char*)in, in.length(), data, &outLen);
    data[outLen] = 0;
    GStuff::xorEncrypt((char*)data, outLen);
    return data;
}



void GStuff::xor_encrypt(char *key, char *input, int n)
{
    long i;
    long keyLength = (long)strlen(key);
    for( i = 0 ; i < n ; i++ )
    {
        input[i]=input[i]^key[i%keyLength];
    }
}

GString GStuff::encryptPwd(GString txt)
{
    int len = txt.length();
    char * buf = new char[len+1];
    GString::GStrncpy( buf, txt, len );
    xor_encrypt(encKey, buf, len);
    return GString(len) + ":"+GString(buf, len);





    xorEncrypt(encKey, txt, txt.length());
    GString test = GString(txt, txt.length());
    test.sayIt();
    int x = test.length();
    printf("len: %i\n", x);
    return GString(len) + ":"+test;
}

GString GStuff::decryptPwd(GString txt)
{
    int len = txt.subString(1, txt.indexOf(":")-1).asInt();
    GString pwd = txt.subString(txt.indexOf(":")+1, txt.length()).strip();
    xorEncrypt(encKey, pwd, len);
    return pwd;

}

GString GStuff::TableNameFromStmt(GString stmt)
{

    if( GString(stmt).upperCase().occurrencesOf(" FROM ") == 0 ) return "";
    stmt = stmt.removeButOne(' ');
    GSeq <GString> words = stmt.split(' ');
    int pos = 0;
    for( pos = 1; pos <= (int) words.numberOfElements(); ++pos )
    {
        if( words.elementAtPosition(pos).upperCase() == "FROM" ) break;
    }
    if( pos == 0 ) return "";
    if( (int)words.numberOfElements() >= pos+1 && words.elementAtPosition(pos+1).occurrencesOf("."))
    {
        return words.elementAtPosition(pos+1);
    }
    else if( (int)words.numberOfElements() >= pos+3 && words.elementAtPosition(pos+2) == ".")
    {
        return words.elementAtPosition(pos+1) + words.elementAtPosition(pos+2) + words.elementAtPosition(pos+3);
    }
    else if( (int)words.numberOfElements() >= pos+1 ) return words.elementAtPosition(pos+1);

    return "";
}

GString GStuff::WhereClauseFromStmt(GString stmt)
{
    GString whereClause = stmt.upperCase();
    if( whereClause.occurrencesOf(" WHERE ") )
    {
        whereClause = stmt.subString(whereClause.indexOf(" WHERE ")+7, whereClause.length()).strip();
        printf("wcl1: %s\n", (char*) whereClause);
        if( whereClause.occurrencesOf(" ORDER ") )whereClause = whereClause.subString(1, whereClause.indexOf(" ORDER ")).strip();
        printf("wcl2: %s\n", (char*) whereClause);
    }
    else whereClause = "";
    return whereClause;
}

GString GStuff::currentWorkDir()
{
#ifdef MAKE_VC
    char buf[256];
    GetCurrentDirectoryA(256, buf);
    return buf;
#else
    char cwd[PATH_MAX];
    if (getcwd(cwd, sizeof(cwd)) != NULL) return cwd;
#endif
    return "";
}

GString GStuff::GetTime()
{

    time_t     now = time(0);
    struct tm  tstruct;
    char       buf[80];
    tstruct = *localtime(&now);    
    strftime(buf, sizeof(buf), "%X", &tstruct);
    int milliSec;
#ifndef MAKE_VC
    struct timeval  tv;
    gettimeofday(&tv, NULL);
    milliSec = tv.tv_usec / 1000;
#else
    SYSTEMTIME st;
    GetSystemTime(&st);
    milliSec = st.wMilliseconds;
#endif
    return GString(buf)+"."+GString(milliSec);
}


std::string GStuff::base64_encode(unsigned char const* bytes_to_encode, unsigned int in_len) {
  std::string ret;
  int i = 0;
  int j = 0;
  unsigned char char_array_3[3];
  unsigned char char_array_4[4];

  while (in_len--) {
    char_array_3[i++] = *(bytes_to_encode++);
    if (i == 3) {
      char_array_4[0] = (char_array_3[0] & 0xfc) >> 2;
      char_array_4[1] = ((char_array_3[0] & 0x03) << 4) + ((char_array_3[1] & 0xf0) >> 4);
      char_array_4[2] = ((char_array_3[1] & 0x0f) << 2) + ((char_array_3[2] & 0xc0) >> 6);
      char_array_4[3] = char_array_3[2] & 0x3f;

      for(i = 0; (i <4) ; i++)
        ret += base64_chars[char_array_4[i]];
      i = 0;
    }
  }

  if (i)
  {
    for(j = i; j < 3; j++)
      char_array_3[j] = '\0';

    char_array_4[0] = (char_array_3[0] & 0xfc) >> 2;
    char_array_4[1] = ((char_array_3[0] & 0x03) << 4) + ((char_array_3[1] & 0xf0) >> 4);
    char_array_4[2] = ((char_array_3[1] & 0x0f) << 2) + ((char_array_3[2] & 0xc0) >> 6);
    char_array_4[3] = char_array_3[2] & 0x3f;

    for (j = 0; (j < i + 1); j++)
      ret += base64_chars[char_array_4[j]];

    while((i++ < 3))
      ret += '=';

  }

  return ret;

}

std::string GStuff::base64_decode(std::string const& encoded_string) {
    long in_len = (long) encoded_string.size();
    long i = 0;
    long j = 0;
    long in_ = 0;
    unsigned char char_array_4[4], char_array_3[3];
    std::string ret;

    //printf("_in: %i, isB64: %i\n", in_, is_base64(encoded_string[in_]));
    //unsigned char cx = encoded_string[in_];
    //int isb = is_base64(encoded_string[in_]);


    while (in_len-- && ( encoded_string[in_] != '=') && is_base64(encoded_string[in_]))
    {
        if(encoded_string[in_] == '\n')
        {
            in_++;
            continue;
        }
        char_array_4[i++] = encoded_string[in_]; in_++;

        if (i ==4) {
            for (i = 0; i <4; i++)
                char_array_4[i] = (unsigned char) base64_chars.find(char_array_4[i]);

            char_array_3[0] = (char_array_4[0] << 2) + ((char_array_4[1] & 0x30) >> 4);
            char_array_3[1] = ((char_array_4[1] & 0xf) << 4) + ((char_array_4[2] & 0x3c) >> 2);
            char_array_3[2] = ((char_array_4[2] & 0x3) << 6) + char_array_4[3];

            for (i = 0; (i < 3); i++)
                ret += char_array_3[i];
            i = 0;
        }
    }

    if (i) {
        for (j = i; j <4; j++)
            char_array_4[j] = 0;

        for (j = 0; j <4; j++)
            char_array_4[j] = (unsigned char)base64_chars.find(char_array_4[j]);

        char_array_3[0] = (char_array_4[0] << 2) + ((char_array_4[1] & 0x30) >> 4);
        char_array_3[1] = ((char_array_4[1] & 0xf) << 4) + ((char_array_4[2] & 0x3c) >> 2);
        char_array_3[2] = ((char_array_4[2] & 0x3) << 6) + char_array_4[3];

        for (j = 0; (j < i - 1); j++) ret += char_array_3[j];
    }

    return ret;
}

void GStuff::convToSQL(GString& input)
{
    if( input.occurrencesOf('\'') <= 2 ) return;
    input = input.strip();
    if( input[1] == '\'' && input[input.length()] == '\'')input = input.subString(2, input.length()-2);

    int occ = input.occurrencesOf('\'');
    if( occ == 0 ) return;

    char * in = new char[input.length() + 1];
    char * out = new char[input.length() + 1 + occ];
    out[input.length() + occ] = '\0';

    GString::GStrcpy( in, (char*) input );
    in[input.length()] = 0;

    char *inPtr, *outPtr;
    outPtr = out;

    for ( inPtr = in; *inPtr != '\0'; inPtr++)
    {
        *outPtr = *inPtr;
        if( *inPtr == '\'' )
        {
            outPtr++;
            *outPtr = *inPtr;
        }
        outPtr++;
    }
    input = "'"+GString(out)+"'";
    delete [] in;
    delete [] out;
}

int GStuff::writeHexToBinFile(GString inString, GString outFile)
{
    std::ofstream outStream((char*)outFile, std::ios_base::binary | std::ios_base::out);
    if( !outStream ) return 1;
    if( outStream.bad() ) return 1;

    char buf[3];
    buf[2] = 0;

    std::string src = (char*)(inString.stripLeading("\\x"));
    std::stringstream inStream(src);
    inStream.flags(std::ios_base::hex);
    while (inStream)
    {
        inStream >> buf[0] >> buf[1];
        long val = strtol(buf, nullptr, 16);
        outStream << static_cast<unsigned char>(val & 0xFF);
    }
    return 0;
}

#ifdef MAKE_VC
int GStuff::runWinCmd(const char* cmd, GString& res, GString& err)
{

    HANDLE g_hChildStd_OUT_Rd = NULL;
    HANDLE g_hChildStd_OUT_Wr = NULL;
    HANDLE g_hChildStd_ERR_Rd = NULL;
    HANDLE g_hChildStd_ERR_Wr = NULL;

    SECURITY_ATTRIBUTES sa;
    // Set the bInheritHandle flag so pipe handles are inherited.
    sa.nLength = sizeof(SECURITY_ATTRIBUTES);
    sa.bInheritHandle = TRUE;
    sa.lpSecurityDescriptor = NULL;
    if (!CreatePipe(&g_hChildStd_ERR_Rd, &g_hChildStd_ERR_Wr, &sa, 0))     { return 1; } // Create a pipe for the child process's STDERR.
    if (!SetHandleInformation(g_hChildStd_ERR_Rd, HANDLE_FLAG_INHERIT, 0)) { return 1; } // Ensure the read handle to the pipe for STDERR is not inherited.
    if (!CreatePipe(&g_hChildStd_OUT_Rd, &g_hChildStd_OUT_Wr, &sa, 0))     { return 1; } // Create a pipe for the child process's STDOUT.
    if (!SetHandleInformation(g_hChildStd_OUT_Rd, HANDLE_FLAG_INHERIT, 0)) { return 1; } // Ensure the read handle to the pipe for STDOUT is not inherited

    PROCESS_INFORMATION piProcInfo;
    STARTUPINFO siStartInfo;

    // Set up members of the PROCESS_INFORMATION structure.
    ZeroMemory(&piProcInfo, sizeof(PROCESS_INFORMATION));

    // Set up members of the STARTUPINFO structure.
    // This structure specifies the STDERR and STDOUT handles for redirection.
    ZeroMemory(&siStartInfo, sizeof(STARTUPINFO));
    siStartInfo.cb = sizeof(STARTUPINFO);
    siStartInfo.hStdError  = g_hChildStd_ERR_Wr;
    siStartInfo.hStdOutput = g_hChildStd_OUT_Wr;
    siStartInfo.dwFlags |= STARTF_USESTDHANDLES;

    // Create the child process.
    bool bSuccess;
    bSuccess = CreateProcess(
        NULL,             // program name
        (char*)cmd,       // command line
        NULL,             // process security attributes
        NULL,             // primary thread security attributes
        TRUE,             // handles are inherited
        CREATE_NO_WINDOW, // creation flags (this is what hides the window)
        NULL,             // use parent's environment
        NULL,             // use parent's current directory
        &siStartInfo,     // STARTUPINFO pointer
        &piProcInfo       // receives PROCESS_INFORMATION
    );

    CloseHandle(g_hChildStd_ERR_Wr);
    CloseHandle(g_hChildStd_OUT_Wr);



    // read output
    #define BUFSIZE 4096
    DWORD dwRead;
    CHAR chBuf[BUFSIZE];
    bool bSuccess2 = FALSE;
    for (;;) { // read stdout
        bSuccess2 = ReadFile(g_hChildStd_OUT_Rd, chBuf, BUFSIZE, &dwRead, NULL);
        if(!bSuccess2 || dwRead == 0) break;
        std::string s(chBuf, dwRead);
        res += s;
    }
    dwRead = 0;
    for (;;) { // read stderr
        bSuccess2 = ReadFile(g_hChildStd_ERR_Rd, chBuf, BUFSIZE, &dwRead, NULL);
        if(!bSuccess2 || dwRead == 0) break;
        std::string s(chBuf, dwRead);
        err += s;
    }

    CloseHandle(g_hChildStd_OUT_Rd);
    CloseHandle(g_hChildStd_ERR_Rd);
    return bSuccess ? 0 : 1;
}
#endif

int GStuff::runSystemCmd(GString cmd, GString &res, GString &err)
{
    res = err = "";
#ifdef MAKE_VC
	//std::unique_ptr<FILE, decltype(&_pclose)> pipe(_popen(cmd, "r"), _pclose);
	GStuff::runWinCmd(cmd, res, err);
#else
    std::array<char, 128> buffer;
    std::string result;	
    std::unique_ptr<FILE, decltype(&pclose)> pipe(popen(cmd, "r"), pclose);
    if (!pipe) {
        err = "Cannot open pipe";
        return 1;
    }
    while (fgets(buffer.data(), static_cast<int>(buffer.size()), pipe.get()) != nullptr) {
        result += buffer.data();
    }
    res = result;
#endif	
    return 0;
}

GString GStuff::tabName(GString table, bool hasContext)
{
    GSeq <GString> dataSeq;
    if( !hasContext && splitTableName(table, &dataSeq) > 1 ) return dataSeq.elementAtPosition(2);
    else if( hasContext && splitTableName(table, &dataSeq) > 2 ) return dataSeq.elementAtPosition(3);
    return "";
}
GString GStuff::tabSchema(GString table, bool hasContext)
{
    GSeq <GString> dataSeq;
    if( !hasContext && splitTableName(table, &dataSeq) > 0 ) return dataSeq.elementAtPosition(1);
    else if( hasContext && splitTableName(table, &dataSeq) > 1 ) return dataSeq.elementAtPosition(2);
    return "";
}

GString GStuff::tabContext(GString table)
{
    GSeq <GString> dataSeq;
    if( splitTableName(table, &dataSeq) > 0 ) return dataSeq.elementAtPosition(1);
    return "";
}

int GStuff::splitTableName(GString table, GSeq <GString> *dataSeq)
{
    if( !table.length() ) return -1;
    table = table.strip();
    GString part;
    while( table.occurrencesOf("."))
    {
        if( table[1] == '\"') part = table.subString(1, table.indexOf("\"", 2));
        else part = table.subString(1, table.indexOf(".")-1 );
        dataSeq->add(part);
        table = table.subString(dataSeq->lastElement().length()+1, table.length()).strip();
        table = table.stripLeading('.');
    }
    if( table.length()) dataSeq->add(table);
    return dataSeq->numberOfElements();
}

GString GStuff::GetEnv(GString env)
{
	GString ret = "";
	#ifdef MAKE_VC
		char* buf = nullptr;
		size_t sz = 0;
		if (_dupenv_s(&buf, &sz, (char*) env) == 0 && buf != nullptr)
		{
			ret = buf;
			free(buf);
		}		
	#else
		ret = getenv(env);
	#endif
	return ret;
}

/***
GString stdStuff::getTxt(GString definer)
{
    for(long i = 1; i <= defSeq.numberOfElements(); ++i )
    {
       if( definer == defSeq.elementAtPosition(i) ) return txtSeq.elementAtPosition(i);
    }
    return "<errTxtSeq>";
}

int stdStuff::fillTxtSeq(int lang)
{
  defSeq.add("BT_OK");
  defSeq.add("BT_EXIT");

   case LANG_EN:
      txtSeq.add("OK");
      txtSeq.add("Exit");
      break;

   return 0;
}
***/
