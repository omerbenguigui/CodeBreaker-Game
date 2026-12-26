#ifdef _WIN32
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <winhttp.h>
#ifdef _MSC_VER
#pragma comment(lib,"winhttp.lib")
#endif
#else
#include <curl/curl.h>
#endif
#include <string.h>
#include <stdlib.h>
#include "accounts.h"
#include "storage.h"

/* Only a public project host and publishable API key belong in the client. */
#include "cloud_config.h"
#ifndef CB_HOST
#define CB_HOST ""
#define CB_KEY ""
#endif
#define PATH_RPC "/rest/v1/rpc/cb_account"
enum { CAP = 524288, SAVE_CAP = 2048 };
static char user[NAME_SIZE], token[65], revision[16];
static char history[CAP], snapshot[SAVE_CAP], reply[CAP+256];
static size_t received;

void clearSecret(void *memory, size_t length) {
    volatile unsigned char *bytes = memory;
    while (length--) *bytes++ = 0;
}

int configured(void) { return *CB_HOST && *CB_KEY; }
int online(void) { return token[0] != 0; }
int cloudHasSave(void) { return snapshot[0] != 0; }

#ifdef _WIN32
#define WIDE_(x) L##x
#define WIDE(x) WIDE_(x)
static int post(char *body) {
    HINTERNET client = WinHttpOpen(L"CodeBreaker", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                  NULL, NULL, 0);
    if (!client) return 0;
    WinHttpSetTimeouts(client, 5000, 5000, 10000, 15000);
    HINTERNET host = WinHttpConnect(client, WIDE(CB_HOST), INTERNET_DEFAULT_HTTPS_PORT, 0);
    HINTERNET request = host ? WinHttpOpenRequest(host,L"POST",WIDE(PATH_RPC),NULL,
                              NULL,NULL,WINHTTP_FLAG_SECURE) : NULL;
    DWORD bytes = (DWORD)strlen(body), status, size = sizeof status;
    DWORD policy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    int ok = request && WinHttpSetOption(request, WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof policy)
        && WinHttpSendRequest(request, L"Content-Type: application/json\r\nAccept: application/json\r\napikey: " WIDE(CB_KEY),
                              (DWORD)-1, body, bytes, bytes, 0)
        && WinHttpReceiveResponse(request,NULL)
        && WinHttpQueryHeaders(request,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,
                               NULL,&status,&size,NULL) && status == 200;
    while (ok) {
        DWORD got;
        ok = received < sizeof reply-1 && WinHttpReadData(request,reply+received,
             (DWORD)(sizeof reply-1-received),&got);
        if (!ok || !got) break;
        received += got;
    }
    if (request) WinHttpCloseHandle(request);
    if (host) WinHttpCloseHandle(host);
    WinHttpCloseHandle(client);
    return ok;
}
#else
static size_t collect(char *data, size_t width, size_t count, void *unused) {
    (void)unused;
    size_t n = width*count;
    if (n >= sizeof reply-received) return 0;
    memcpy(reply+received,data,n);
    received += n;
    return n;
}
static int post(char *body) {
    CURL *client = curl_easy_init();
    if (!client) return 0;
    struct curl_slist *headers = curl_slist_append(NULL,"Content-Type: application/json");
    headers = curl_slist_append(headers,"Accept: application/json");
    headers = curl_slist_append(headers,"apikey: " CB_KEY);
    curl_easy_setopt(client,CURLOPT_HTTPHEADER,headers);
#ifdef CB_TEST_LOOPBACK
    curl_easy_setopt(client,CURLOPT_URL,"http://127.0.0.1:" CB_HOST PATH_RPC);
#else
    curl_easy_setopt(client,CURLOPT_URL,"https://" CB_HOST PATH_RPC);
#endif
    curl_easy_setopt(client,CURLOPT_POSTFIELDS,body);
    curl_easy_setopt(client,CURLOPT_WRITEFUNCTION,collect);
    curl_easy_setopt(client,CURLOPT_TIMEOUT,20L);
    long status = 0;
    int ok = curl_easy_perform(client)==CURLE_OK &&
             curl_easy_getinfo(client,CURLINFO_RESPONSE_CODE,&status)==CURLE_OK && status==200;
    curl_easy_cleanup(client);
    curl_slist_free_all(headers);
    return ok;
}
#endif

/* Only allowlisted names, hexadecimal strings and fixed separators enter JSON. */
static int rpc(const char *op, const char *name, const char *proof, const char *payload) {
    received = 0;
    clearSecret(reply,sizeof reply);
    size_t capacity = strlen(payload)+512;
    char *body = malloc(capacity);
    if (!body) return 0;
    int n = snprintf(body,capacity,
        "{\"op\":\"%s\",\"handle\":\"%s\",\"proof\":\"%s\",\"payload\":\"%s\"}",
        op,name,proof,payload);
    int ok = n>0 && (size_t)n<capacity && post(body);
    clearSecret(body,capacity);
    free(body);
    reply[received] = 0;
    /* PostgREST encodes the scalar result as a JSON string. The protocol
       alphabet contains only letters, digits and the two separators. */
    if (!ok || received < 3 || reply[0] != '"' || reply[received-1] != '"') return 0;
    received -= 2;
    memmove(reply, reply+1, received);
    reply[received] = 0;
    return strspn(reply,"abcdefghijklmnopqrstuvwxyz0123456789:|")==received;
}

static const char digits[] = "0123456789abcdef";
static int validHex(const char *s) {
    return strlen(s)%2==0 && strspn(s,digits)==strlen(s);
}

void signOut(void) {
    if (online()) rpc("logout",user,token,"");
    clearSecret(token,sizeof token);
    clearSecret(reply,sizeof reply);
    clearSecret(snapshot,sizeof snapshot);
    clearSecret(history,sizeof history);
}

int signIn(const char *name, const char *password, int create) {
    if (!configured() || !validName(name) ||
        strspn(name,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_. -")!=strlen(name)) {
        puts("Use letters A-Z, digits, spaces, dots, underscores or hyphens.");
        return 0;
    }
    char proof[145] = {0};
    size_t length = strlen(password);
    if (length<8 || length>72) { puts("Use 8-72 password bytes."); return 0; }
    for (size_t i=0; i<length; i++) {
        unsigned char c = (unsigned char)password[i];
        proof[2*i]=digits[c>>4];
        proof[2*i+1]=digits[c&15];
    }
    int ok = rpc(create?"register":"login",name,proof,"");
    clearSecret(proof,sizeof proof);
    if (!ok) { puts("Account service unavailable."); return 0; }
    if (!strcmp(reply,"limited")) { puts("Too many attempts. Try again in a minute."); return 0; }
    if (!strcmp(reply,"taken")) { puts("Username already taken. Try another or log in."); return 0; }
    if (!strcmp(reply,"denied")) { puts("Incorrect username or password. Wait two seconds before retrying."); return 0; }
    char *rev=strchr(reply,':');
    if (!rev) return 0;
    *rev++=0;
    char *save=strchr(rev,':');
    if (!save) return 0;
    *save++=0;
    char *log=strchr(save,'|');
    if (!log) return 0;
    *log++=0;
    if (strlen(reply)!=64 || !validHex(reply) || !*rev || strlen(rev)>=sizeof revision ||
        strspn(rev,"0123456789")!=strlen(rev) || strlen(save)>=sizeof snapshot ||
        strlen(log)>=sizeof history || !validHex(save) || !validHex(log)) return 0;
    strcpy(snapshot,save);
    strcpy(history,log);
    strcpy(revision,rev);
    strcpy(token,reply);
    strcpy(user,name);
    clearSecret(reply,sizeof reply);
    return 1;
}

FILE *cloudRead(int log) {
    const char *data = log ? history : snapshot;
#ifdef _WIN32
    wchar_t dir[MAX_PATH], path[MAX_PATH];
    DWORD len = GetTempPathW(MAX_PATH,dir);
    if (!len || len >= MAX_PATH || !GetTempFileNameW(dir,L"cbr",0,path)) return NULL;
    FILE *file = _wfopen(path,L"w+bD");
    if (!file) DeleteFileW(path);
#else
    FILE *file = tmpfile();
#endif
    if (log < 0) return file;
    if (!file) return NULL;
    for (; *data; data+=2) {
        int c = (int)((strchr(digits,data[0])-digits)*16 + (strchr(digits,data[1])-digits));
        if (fputc(c,file)==EOF) { fclose(file); return NULL; }
    }
    rewind(file);
    return file;
}

int cloudWrite(FILE *file, int finished) {
    if (!file || ferror(file) || fflush(file) || fseek(file,0,SEEK_SET)) return 0;
    char *payload=malloc(CAP+32);
    if (!payload) return 0;
    int offset=snprintf(payload,CAP+32,"%s:",revision);
    char *save=payload+offset, *log=NULL, *out=save;
    if (finished) {
        *out++='|';
        log=out;
        strcpy(log,history);
        out+=strlen(log);
    }
    int c;
    while ((c=fgetc(file))!=EOF) {
        if (out-save>=CAP-4 || (!finished && out-save>=SAVE_CAP-2)) { free(payload); return 0; }
        *out++=digits[c>>4];
        *out++=digits[c&15];
    }
    if (!finished) {
        if ((size_t)(out-save)+strlen(history)+2>=CAP) { free(payload); return 0; }
        *out++='|';
        strcpy(out,history);
    } else *out=0;
    int ok=!ferror(file) && rpc("sync",user,token,payload) && strlen(reply)<sizeof revision
        && strspn(reply,"0123456789")==strlen(reply);
    if (ok) {
        strcpy(revision,reply);
        if (finished) { snapshot[0]=0; strcpy(history,log); }
        else { *strchr(save,'|')=0; strcpy(snapshot,save); }
    }
    free(payload);
    return ok;
}
