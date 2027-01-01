///////////////////////////////////////////////////////////////////////////////
// This file is part of the chustd library
// Copyright (C) ChuTeam
// For conditions of distribution and use, see copyright notice in chustd.h
///////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "System.h"

#include "String.h"
#include "File.h"

namespace chustd {\

///////////////////////////////////////////////////////////////////////////////
// Gets a system timer time in milliseconds
uint32 System::GetTime()
{
#if defined(_WIN32)
	return GetTickCount();

#elif defined(__linux__)
	timespec ts = {};
	clock_gettime(CLOCK_MONOTONIC, &ts);
	int64 ret = ts.tv_sec;
	ret *= 1000000000;
	ret += ts.tv_nsec;
	ret /= 1000000;
	return static_cast<uint32>(ret);
#endif
}

///////////////////////////////////////////////////////////////////////////////
// Gets a system timer time in microseconds
uint64 System::GetTime64()
{
#if defined(_WIN32)
	return GetTickCount()*1000;

#elif defined(__linux__)
	timespec ts = {};
	clock_gettime(CLOCK_MONOTONIC, &ts);
	int64 ret = ts.tv_sec;
	ret *= 1000000000;
	ret += ts.tv_nsec;
	ret /= 1000;
	return static_cast<uint32>(ret);
#endif
}

///////////////////////////////////////////////////////////////////////////////
int System::GetProcessorCount()
{
#if defined(_WIN32)
	SYSTEM_INFO info;
	::GetSystemInfo(&info);
	const int count = static_cast<int>(info.dwNumberOfProcessors);

#elif defined(__linux__)
	const int count = static_cast<int>(sysconf(_SC_NPROCESSORS_ONLN));
#endif
	return count < 1 ? 1 : count;
}

///////////////////////////////////////////////////////////////////////////////
int64 System::GetAvailableMemory()
{
#if defined(_WIN32)
	MEMORYSTATUSEX status;
	status.dwLength = sizeof(status);
	if( !::GlobalMemoryStatusEx(&status) )
	{
		return 0;
	}
	// A 32-bit process is limited by its address space
	const DWORDLONG available = status.ullAvailPhys < status.ullAvailVirtual ? status.ullAvailPhys : status.ullAvailVirtual;
	return static_cast<int64>(available);

#elif defined(__linux__)
	// The count of available pages does not include the disk cache, so use the total
	return static_cast<int64>(sysconf(_SC_PHYS_PAGES)) * sysconf(_SC_PAGESIZE);
#endif
}

///////////////////////////////////////////////////////////////////////////////
String System::GetFontsDirectory()
{
#if defined(_WIN32)
	wchar szPath[MAX_PATH];
	if( SHGetSpecialFolderPathW(nullptr, szPath, CSIDL_FONTS, FALSE) )
	{
		return String(szPath);
	}
	return String();

#elif defined(__linux__)
	return String();
#endif
}

///////////////////////////////////////////////////////////////////////////////
String System::GetUserConfigDirectory()
{
#if defined(_WIN32)
	wchar szPath[MAX_PATH];
	if( SHGetSpecialFolderPathW(nullptr, szPath, CSIDL_APPDATA, TRUE) )
	{
		return String(szPath);
	}
	return String();

#elif defined(__linux__)
	struct passwd* pw = getpwuid(getuid());
	const char* homedir = pw->pw_dir;
	return FilePath::Combine(String(homedir), ".config");
#endif
}

///////////////////////////////////////////////////////////////////////////////
}
