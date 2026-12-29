// Copyright (C) 2026 Nourpo
// SPDX-License-Identifier: GPL-3.0-only

// Platform-specific Unicode conversion, non-replacing filesystem handoff and Shell integration.
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <string>
#include <vector>
#include <algorithm>
using namespace std;
using raw = const unsigned char*;
static wstring decodepage(const char* p, int len, int cp, int flags=0) {
    int n=MultiByteToWideChar(cp,flags,p,len,nullptr,0);
    wstring out(n,L'\0');
    if(n) MultiByteToWideChar(cp,flags,p,len,out.data(),n);
    return out;
}
static wstring wide(raw bytes, size_t n){return decodepage((const char*)bytes,(int)n,CP_UTF8,MB_ERR_INVALID_CHARS);}
extern "C" long long sat_ticks(){ return (long long)GetTickCount64(); }
// Derive the absolute tools path from the executable, never from a movie,
// the process working directory, an environment variable or a shortcut.
extern "C" int sat_media_dir(unsigned char* dest,size_t cap) {
    wchar_t file[32768];
    DWORD n=GetModuleFileNameW(nullptr,file,32768);
    if (!n || n>=32768 || !dest || !cap || cap>INT_MAX) return 0;
    wstring path(file,n);
    auto slash=path.find_last_of(L"\\/");
    if (slash==wstring::npos) return 0;
    path.resize(slash+1);
    path+=L"tools";
    auto attr=GetFileAttributesW(path.c_str());
    if (attr==INVALID_FILE_ATTRIBUTES || !(attr&FILE_ATTRIBUTE_DIRECTORY)) return 0;
    return WideCharToMultiByte(CP_UTF8,0,path.data(),(int)path.length(),
        reinterpret_cast<char*>(dest),(int)cap,nullptr,nullptr);
}
extern "C" int sat_commit(raw from,size_t n,raw to,size_t m){
    return MoveFileW(wide(from,n).c_str(),wide(to,m).c_str())?1:0;
}
extern "C" void sat_reveal(raw bytes,size_t n,int play){
    auto path=wide(bytes,n);
    if(play && path.size()>4 && _wcsicmp(path.c_str()+path.size()-4,L".mp4")==0)
        ShellExecuteW(nullptr,L"open",path.c_str(),nullptr,nullptr,SW_SHOW);
    else {
        auto args=L"/select,\""+path+L"\"";
        wchar_t dir[MAX_PATH+1]={}; GetWindowsDirectoryW(dir,MAX_PATH);
        ShellExecuteW(nullptr,L"open",(wstring(dir)+L"\\explorer.exe").c_str(),args.c_str(),nullptr,SW_SHOW);
    }
}
extern "C" int sat_scratch(unsigned char* dest,size_t cap){
    wchar_t temp[32768]={};
    if(!GetTempPathW(32767,temp)) return 0;
    for(int i=0;i<100;i++){
        auto p=wstring(temp)+L"satr-"+to_wstring(GetCurrentProcessId())+L"-"+to_wstring(GetTickCount64())+L"-"+to_wstring(i);
        if(CreateDirectoryW(p.c_str(),nullptr))
            return WideCharToMultiByte(CP_UTF8,0,p.data(),(int)p.size(),(char*)dest,(int)cap,nullptr,nullptr);
    }
    return 0;
}
extern "C" int sat_decode(raw bytes,size_t n,int page,raw dest,size_t m){
    HANDLE f=CreateFileW(wide(bytes,n).c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(f==INVALID_HANDLE_VALUE) return 0;
    LARGE_INTEGER len;
    if(!GetFileSizeEx(f,&len)||len.QuadPart<=0||len.QuadPart>33554432){CloseHandle(f);return 0;}
    vector<unsigned char> data((size_t)len.QuadPart);
    DWORD actual=0;
    bool ok=ReadFile(f,data.data(),(DWORD)data.size(),&actual,nullptr)&&actual==data.size();
    CloseHandle(f); if(!ok) return 0;
    wstring str;
    if(page==0&&actual>=2&&(data[0]|data[1])==255&&((data[0]==255&&data[1]==254)||(data[0]==254&&data[1]==255))){
        bool le=data[0]==255;
        for(DWORD i=2;i+1<actual;i+=2) str.push_back(le?(data[i]|data[i+1]<<8):(data[i]<<8|data[i+1]));
        page=1200;
    }else{
        int offset=actual>=3&&data[0]==239&&data[1]==187&&data[2]==191?3:0;
        auto p=(const char*)data.data()+offset;
        if(page==0 || page==65001){
            str=decodepage(p,actual-offset,65001,MB_ERR_INVALID_CHARS);
            if(page==0)page=str.empty()?1256:65001;
        }
        if(page==1256||page==1252)str=decodepage(p,actual-offset,page);
    }
    if(str.empty()||str.find(L'\0')!=wstring::npos)return 0;
    int l=WideCharToMultiByte(65001,WC_ERR_INVALID_CHARS,str.data(),(int)str.size(),nullptr,0,nullptr,nullptr);
    if(l<=0)return 0;
    vector<char> output(l);
    WideCharToMultiByte(65001,0,str.data(),(int)str.size(),output.data(),l,nullptr,nullptr);
    f=CreateFileW(wide(dest,m).c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(f==INVALID_HANDLE_VALUE)return 0;
    ok=WriteFile(f,output.data(),l,&actual,nullptr)&&actual==(DWORD)l;
    CloseHandle(f);return ok?page:0;
}
