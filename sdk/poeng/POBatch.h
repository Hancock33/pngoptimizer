/////////////////////////////////////////////////////////////////////////////////////
// This file is part of the poeng library, part of the PngOptimizer application
// Copyright (C) Hadrien Nilsson - psydk.org
// This library is distributed under the terms of the GNU LESSER GENERAL PUBLIC LICENSE
// See License.txt for the full license.
/////////////////////////////////////////////////////////////////////////////////////
#ifndef POENG_POBATCH_H
#define POENG_POBATCH_H

#include "POEngine.h"

///////////////////////////////////////////////////////////////////////////////////////////////////
// Optimizes a list of files, several files at the same time.
//
// Each worker thread owns a private POEngine. Progress messages are queued per file, and are fired
// by the thread that called Run(), in the order of the list. So from the outside there is no
// difference with a sequential optimization: one line per file, always the same order, and no
// callback coming from an unexpected thread.
class POBatch
{
public:
	struct Job
	{
		String filePath;
		String displayDir;

		// Result
		POEngine::OptiInfo optiInfo;
		bool success;
		bool skipped; // true if not done because of POEngine::RequestCancel

		Job() : success(false), skipped(false), next(-1), isFirst(true), done(false) {}

	private:
		friend class POBatch;
		int  next;    // Next job to be done by the same worker, -1 if none
		bool isFirst; // false if this job is the "next" of another one
		bool done;
		Array<POEngine::ProgressingArg> messages; // Messages not displayed yet
	};

	void Add(const String& filePath, const String& displayDir);
	int  GetJobCount() const { return m_jobs.GetSize(); }
	const Job& GetJob(int index) const { return *m_jobs[index]; }

	void Run(POEngine& engine);

	POBatch();

	// Public for unit testing
	int  LinkConflictingJobs();
	static int   ComputeWorkerCount(int wantedCount, int groupCount, int processorCount,
	                                int64 availableMemory, int64 memoryPerWorker);
	static int64 EstimateMemory(const String& filePath);

private:
	class Worker;

	PtrArray<Job>   m_jobs;
	CriticalSection m_lock;         // Protects m_nextJob, Job::done and Job::messages
	Semaphore       m_semProgress;  // Incremented when a job has something new to tell
	int             m_nextJob;      // Next job to look at when a worker is available
	const POEngine* m_pOwner;       // Engine given to Run(), tells if the batch is cancelled

private:
	void DoJob(POEngine& engine, Job& job);
	int64 EstimateLargestMemory() const;
	int  TakeJob();
	bool RunParallel(POEngine& engine, int workerCount);
	void RunSequential(POEngine& engine);

	POBatch(const POBatch&);
	POBatch& operator=(const POBatch&);
};

#endif
