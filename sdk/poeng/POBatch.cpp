/////////////////////////////////////////////////////////////////////////////////////
// This file is part of the poeng library, part of the PngOptimizer application
// Copyright (C) Hadrien Nilsson - psydk.org
// This library is distributed under the terms of the GNU LESSER GENERAL PUBLIC LICENSE
// See License.txt for the full license.
/////////////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "POBatch.h"

#include <stdlib.h> // qsort

// Upper limit for the number of files optimized at the same time
static const int k_maxWorkerCount = 64;

// In automatic mode, memory we want to have for a file when its size cannot be guessed
static const int64 k_unknownMemory = 512 * 1024 * 1024;

// Memory used whatever the size of the image
static const int64 k_baseMemory = 32 * 1024 * 1024;

///////////////////////////////////////////////////////////////////////////////////////////////////
class POBatch::Worker
{
public:
	Worker(POBatch& batch, const POEngine& model) : m_batch(batch), m_currentJob(-1)
	{
		m_engine.CopyOptionsFrom(model);
		m_engine.Progressing.Connect(this, &Worker::OnEngineProgressing);
	}

	bool Start() { return m_thread.Start(&ThreadProcStatic, this); }
	void WaitForExit() { m_thread.WaitForExit(); }

private:
	POBatch& m_batch;
	POEngine m_engine;
	Thread   m_thread;
	int      m_currentJob;

private:
	static int ThreadProcStatic(void* arg)
	{
		static_cast<Worker*>(arg)->ThreadProc();
		return 0;
	}

	void ThreadProc()
	{
		for(;;)
		{
			int index = m_batch.TakeJob();
			if( index < 0 )
			{
				break;
			}
			for(; index >= 0; index = m_batch.m_jobs[index]->next)
			{
				m_currentJob = index;
				Job& job = *m_batch.m_jobs[index];
				m_batch.DoJob(m_engine, job);
				{
					TmpLock lock(m_batch.m_lock);
					job.done = true;
				}
				m_batch.m_semProgress.Increment();
			}
		}
	}

	void OnEngineProgressing(const POEngine::ProgressingArg& arg)
	{
		{
			TmpLock lock(m_batch.m_lock);
			m_batch.m_jobs[m_currentJob]->messages.Add(arg);
		}
		m_batch.m_semProgress.Increment();
	}

	Worker(const Worker&);
	Worker& operator=(const Worker&);
};

///////////////////////////////////////////////////////////////////////////////////////////////////
POBatch::POBatch() : m_nextJob(0), m_pOwner(nullptr)
{
}

///////////////////////////////////////////////////////////////////////////////////////////////////
void POBatch::Add(const String& filePath, const String& displayDir)
{
	Job* pJob = new Job;
	pJob->filePath = filePath;
	pJob->displayDir = displayDir;
	m_jobs.Add(pJob);
}

///////////////////////////////////////////////////////////////////////////////////////////////////
// Optimizes all the files. Returns when everything is finished.
//
// [in] engine  Provides the settings and fires the progress messages
///////////////////////////////////////////////////////////////////////////////////////////////////
void POBatch::Run(POEngine& engine)
{
	m_pOwner = &engine;

	const int groupCount = LinkConflictingJobs();
	const int wantedCount = engine.m_settings.jobCount;

	// The file headers are only read when the count is automatic
	const int64 memoryPerWorker = wantedCount <= 0 ? EstimateLargestMemory() : k_unknownMemory;
	const int workerCount = ComputeWorkerCount(wantedCount, groupCount, System::GetProcessorCount(),
	                                           System::GetAvailableMemory(), memoryPerWorker);

	if( workerCount <= 1 || !RunParallel(engine, workerCount) )
	{
		RunSequential(engine);
	}
}

///////////////////////////////////////////////////////////////////////////////////////////////////
void POBatch::RunSequential(POEngine& engine)
{
	for(int i = 0; i < m_jobs.GetSize(); ++i)
	{
		DoJob(engine, *m_jobs[i]);
	}
}

///////////////////////////////////////////////////////////////////////////////////////////////////
void POBatch::DoJob(POEngine& engine, Job& job)
{
	if( m_pOwner->IsCancelRequested() )
	{
		job.skipped = true;
		return;
	}
	job.success = engine.OptimizeFileDiskWithReport(job.filePath, job.displayDir, job.optiInfo);
}

///////////////////////////////////////////////////////////////////////////////////////////////////
// Returns false if no worker at all could be started. In that case nothing was done.
///////////////////////////////////////////////////////////////////////////////////////////////////
bool POBatch::RunParallel(POEngine& engine, int workerCount)
{
	if( !m_semProgress.Create() )
	{
		return false;
	}

	m_nextJob = 0;
	PtrArray<Worker> workers;
	for(int i = 0; i < workerCount; ++i)
	{
		Worker* pWorker = new Worker(*this, engine);
		if( !pWorker->Start() )
		{
			// Carry on with the workers we already have
			delete pWorker;
			break;
		}
		workers.Add(pWorker);
	}
	if( workers.IsEmpty() )
	{
		return false;
	}

	// Display the progress of the first unfinished file as it comes. The messages
	// of the following files stay in their queues until it is their turn.
	int current = 0;
	while( current < m_jobs.GetSize() )
	{
		Job& job = *m_jobs[current];
		Array<POEngine::ProgressingArg> messages;
		bool done = false;
		{
			TmpLock lock(m_lock);
			messages = job.messages;
			job.messages.Clear();
			done = job.done;
		}
		// Not under the lock: a slow display must not slow down the workers
		for(int i = 0; i < messages.GetSize(); ++i)
		{
			engine.Progressing.Fire(messages[i]);
		}
		if( done )
		{
			current++;
		}
		else if( messages.IsEmpty() )
		{
			m_semProgress.Wait();
		}
	}

	for(int i = 0; i < workers.GetSize(); ++i)
	{
		workers[i]->WaitForExit();
	}
	return true;
}

///////////////////////////////////////////////////////////////////////////////////////////////////
// Gets the index of the next job to do, -1 if there is nothing left
///////////////////////////////////////////////////////////////////////////////////////////////////
int POBatch::TakeJob()
{
	TmpLock lock(m_lock);
	while( m_nextJob < m_jobs.GetSize() )
	{
		const int index = m_nextJob++;
		if( m_jobs[index]->isFirst )
		{
			return index;
		}
	}
	return -1;
}

///////////////////////////////////////////////////////////////////////////////////////////////////
struct JobKey
{
	uint64 hash;
	int    index;
};

static int CompareJobKeys(const void* pA, const void* pB)
{
	const JobKey& a = *static_cast<const JobKey*>(pA);
	const JobKey& b = *static_cast<const JobKey*>(pB);
	if( a.hash != b.hash )
	{
		return a.hash < b.hash ? -1 : 1;
	}
	return a.index - b.index;
}

// Two files that could write to, rename or delete the same path get the same hash
static uint64 ComputeConflictHash(const String& filePath)
{
	String dir, name;
	FilePath::Split(FilePath::GetFullPath(filePath), dir, name);

	// foo.gif, foo.bmp and foo.png all give foo.png
	name = FilePath::RemoveExtension(name);

	// _foo.png is the backup of foo.png
	int start = 0;
	while( start < name.GetLength() && name.GetAt(start) == '_' )
	{
		start++;
	}
	const String key = (dir + "/" + name.Mid(start)).ToLowerCase();

	// FNV-1a. A collision is harmless, unrelated files would just not be done in parallel.
	uint64 hash = 14695981039346656037ULL;
	for(int i = 0; i < key.GetLength(); ++i)
	{
		const wchar c = FilePath::IsSeparator(key.GetAt(i)) ? wchar('/') : wchar(key.GetAt(i));
		hash = (hash ^ c) * 1099511628211ULL;
	}
	return hash;
}

///////////////////////////////////////////////////////////////////////////////////////////////////
// Chains the jobs that involve the same files on disk, so they are done one after the other, in the
// order of the list.
//
// Returns the number of independent groups
///////////////////////////////////////////////////////////////////////////////////////////////////
int POBatch::LinkConflictingJobs()
{
	const int jobCount = m_jobs.GetSize();
	if( jobCount == 0 )
	{
		return 0;
	}
	Array<JobKey> keys;
	keys.SetSize(jobCount);
	for(int i = 0; i < jobCount; ++i)
	{
		keys[i].hash = ComputeConflictHash(m_jobs[i]->filePath);
		keys[i].index = i;
	}
	qsort(&keys[0], jobCount, sizeof(JobKey), &CompareJobKeys);

	int groupCount = 1;
	for(int i = 1; i < jobCount; ++i)
	{
		if( keys[i - 1].hash == keys[i].hash )
		{
			m_jobs[keys[i - 1].index]->next = keys[i].index;
			m_jobs[keys[i].index]->isFirst = false;
		}
		else
		{
			groupCount++;
		}
	}
	return groupCount;
}

//////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static uint32 ReadLe16(const uint8* p) { return p[0] | (p[1] << 8); }
static uint32 ReadLe32(const uint8* p) { return ReadLe16(p) | (ReadLe16(p + 2) << 16); }
static uint32 ReadBe32(const uint8* p)
{
	return (static_cast<uint32>(p[0]) << 24) | (p[1] << 16) | (p[2] << 8) | p[3];
}

static int64 MemoryForImage(int64 width, int64 height, int bytesPerPixel)
{
	if( width <= 0 || height <= 0 || width > 0xffffff || height > 0xffffff )
	{
		return k_unknownMemory;
	}
	return k_baseMemory + width * height * bytesPerPixel;
}

///////////////////////////////////////////////////////////////////////////////////////////////////
// Guesses the peak memory needed to optimize a file, from its header. The bytes per pixel come from
// measures of the memory used by PngOptimizerCL.
// Returns k_unknownMemory if the size of the image cannot be known cheaply (GIF, APNG, bad file).
///////////////////////////////////////////////////////////////////////////////////////////////////
int64 POBatch::EstimateMemory(const String& filePath)
{
	File file;
	if( !file.Open(filePath) )
	{
		return k_unknownMemory;
	}
	uint8 header[33];
	if( file.Read(header, sizeof(header)) != static_cast<int>(sizeof(header)) )
	{
		return k_unknownMemory;
	}

	const String ext = FilePath::GetExtension(filePath).ToLowerCase();
	if( ext == "png" )
	{
		if( ReadBe32(header) != 0x89504e47 || ReadBe32(header + 12) != 0x49484452 ) // IHDR
		{
			return k_unknownMemory;
		}
		const int bitDepth = header[24];
		int bytesPerPixel = 0;
		switch( header[25] ) // Color type
		{
		case 0: bytesPerPixel = 8; break;  // Grey
		case 2: bytesPerPixel = 26; break; // RGB
		case 3: bytesPerPixel = 12; break; // Palette
		case 4: bytesPerPixel = 16; break; // Grey + alpha
		case 6: bytesPerPixel = 40; break; // RGBA
		default:
			return k_unknownMemory;
		}
		if( bitDepth == 16 )
		{
			bytesPerPixel *= 2;
		}

		// An animated PNG has an acTL chunk before the image data, and its frame count is unknown
		int64 position = 33; // After IHDR
		for(;;)
		{
			uint8 chunk[8];
			if( !file.SetPosition(position) || file.Read(chunk, sizeof(chunk)) != static_cast<int>(sizeof(chunk)) )
			{
				return k_unknownMemory;
			}
			const uint32 name = ReadBe32(chunk + 4);
			if( name == 0x6163544c ) // acTL
			{
				return k_unknownMemory;
			}
			if( name == 0x49444154 ) // IDAT
			{
				break;
			}
			position += 12 + static_cast<int64>(ReadBe32(chunk));
		}
		return MemoryForImage(ReadBe32(header + 16), ReadBe32(header + 20), bytesPerPixel);
	}
	if( ext == "bmp" )
	{
		if( header[0] != 'B' || header[1] != 'M' || ReadLe32(header + 14) < 40 )
		{
			return k_unknownMemory;
		}
		const int32 height = static_cast<int32>(ReadLe32(header + 22)); // Negative if top-down
		return MemoryForImage(static_cast<int32>(ReadLe32(header + 18)), height < 0 ? -static_cast<int64>(height) : height, 40);
	}
	if( ext == "tga" )
	{
		return MemoryForImage(ReadLe16(header + 12), ReadLe16(header + 14), 40);
	}
	return k_unknownMemory;
}

///////////////////////////////////////////////////////////////////////////////////////////////////
// Any file can be processed at the same time as any other, so the largest one sets the allowance
int64 POBatch::EstimateLargestMemory() const
{
	int64 largest = k_baseMemory;
	for(int i = 0; i < m_jobs.GetSize(); ++i)
	{
		const int64 memory = EstimateMemory(m_jobs[i]->filePath);
		if( memory > largest )
		{
			largest = memory;
		}
	}
	return largest;
}

///////////////////////////////////////////////////////////////////////////////////////////////////
// [in] wantedCount      Number of files to optimize at the same time, 0 for automatic
// [in] groupCount       Number of independent groups of jobs
// [in] processorCount   Used in automatic mode
// [in] availableMemory  Used in automatic mode
// [in] memoryPerWorker  Used in automatic mode
///////////////////////////////////////////////////////////////////////////////////////////////////
int POBatch::ComputeWorkerCount(int wantedCount, int groupCount, int processorCount,
                                int64 availableMemory, int64 memoryPerWorker)
{
	int count = wantedCount;
	if( count <= 0 )
	{
		count = processorCount;

		// Decoded images can be large, avoid memory exhaustion
		const int64 memoryCount = availableMemory / memoryPerWorker;
		if( memoryCount < count )
		{
			count = static_cast<int>(memoryCount);
		}
	}
	if( count > k_maxWorkerCount )
	{
		count = k_maxWorkerCount;
	}
	if( count > groupCount )
	{
		count = groupCount;
	}
	return count < 1 ? 1 : count;
}
