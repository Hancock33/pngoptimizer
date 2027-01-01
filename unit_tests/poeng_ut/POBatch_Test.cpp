#include "stdafx.h"
#include <poeng/POBatch.h>

// 4x4 RGB image, not compressed
static const uint8 k_png[] = {
	0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d,
	0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x04,
	0x08, 0x02, 0x00, 0x00, 0x00, 0x26, 0x93, 0x09, 0x29, 0x00, 0x00, 0x00,
	0x3f, 0x49, 0x44, 0x41, 0x54, 0x78, 0x01, 0x01, 0x34, 0x00, 0xcb, 0xff,
	0x00, 0x10, 0x20, 0x30, 0x10, 0x20, 0x30, 0x10, 0x20, 0x30, 0x10, 0x20,
	0x30, 0x00, 0x10, 0x20, 0x30, 0x10, 0x20, 0x30, 0x10, 0x20, 0x30, 0x10,
	0x20, 0x30, 0x00, 0x10, 0x20, 0x30, 0x10, 0x20, 0x30, 0x10, 0x20, 0x30,
	0x10, 0x20, 0x30, 0x00, 0x10, 0x20, 0x30, 0x10, 0x20, 0x30, 0x10, 0x20,
	0x30, 0x10, 0x20, 0x30, 0x9a, 0x34, 0x06, 0x01, 0xd9, 0x46, 0xa9, 0x5d,
	0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82
};

static const int64 k_mb = 1024 * 1024;

static bool WriteBytes(const String& path, const uint8* bytes, int size)
{
	File file;
	return file.Open(path, File::modeWrite) && file.Write(bytes, size) == size;
}

static int64 SizeOf(const String& path)
{
	File file;
	return file.Open(path) ? file.GetSize() : -1;
}

static int CountGroups(const char* path0, const char* path1, const char* path2 = nullptr)
{
	POBatch batch;
	batch.Add(path0, "");
	batch.Add(path1, "");
	if( path2 )
	{
		batch.Add(path2, "");
	}
	return batch.LinkConflictingJobs();
}

TEST(POBatch, FilesWritingTheSameOutputAreGrouped)
{
	ASSERT_EQ(1, CountGroups("dir/foo.gif", "dir/foo.bmp", "dir/foo.png"));
	ASSERT_EQ(1, CountGroups("dir/foo.png", "dir/_foo.png", "dir/__FOO.tga"));
	ASSERT_EQ(1, CountGroups("dir/foo.png", "DIR/foo.gif"));
#if defined(_WIN32)
	ASSERT_EQ(1, CountGroups("dir\\foo.png", "dir/foo.gif"));
#endif
}

TEST(POBatch, UnrelatedFilesAreNotGrouped)
{
	ASSERT_EQ(3, CountGroups("dir/foo.png", "dir/bar.png", "other/foo.png"));
}

TEST(POBatch, WorkerCount)
{
	const int64 gb = 1024 * k_mb;
	// Automatic: limited by the processors, then the memory, then the files
	ASSERT_EQ(16,  POBatch::ComputeWorkerCount(0, 100, 16, 32 * gb, 512 * k_mb));
	ASSERT_EQ(8,   POBatch::ComputeWorkerCount(0, 100, 16, 4 * gb, 512 * k_mb));
	ASSERT_EQ(3,   POBatch::ComputeWorkerCount(0, 3, 16, 32 * gb, 512 * k_mb));
	ASSERT_EQ(1,   POBatch::ComputeWorkerCount(0, 100, 16, 100 * k_mb, 512 * k_mb));
	ASSERT_EQ(64,  POBatch::ComputeWorkerCount(0, 100, 128, 256 * gb, 512 * k_mb));
	// Set by the user: processors and memory are ignored
	ASSERT_EQ(12,  POBatch::ComputeWorkerCount(12, 100, 2, 0, 512 * k_mb));
	ASSERT_EQ(64,  POBatch::ComputeWorkerCount(99, 100, 2, 0, 512 * k_mb));
	ASSERT_EQ(1,   POBatch::ComputeWorkerCount(4, 0, 2, 0, 512 * k_mb));
}

TEST(POBatch, EstimateMemory)
{
	uint8 png[sizeof(k_png)];
	Memory::Copy(png, k_png, sizeof(k_png));
	png[18] = 0x10; // Width 4100
	png[22] = 0x10; // Height 4100
	ASSERT_TRUE( WriteBytes("batch_estimate.png", png, sizeof(png)) );
	ASSERT_EQ(32 * k_mb + 4100 * 4100 * 26LL, POBatch::EstimateMemory("batch_estimate.png"));

	// Unknown: missing file, not a PNG, animated PNG
	ASSERT_EQ(512 * k_mb, POBatch::EstimateMemory("batch_missing.png"));
	png[0] = 0;
	ASSERT_TRUE( WriteBytes("batch_estimate.png", png, sizeof(png)) );
	ASSERT_EQ(512 * k_mb, POBatch::EstimateMemory("batch_estimate.png"));
	png[0] = k_png[0];
	Memory::Copy(png + 37, "acTL", 4);
	ASSERT_TRUE( WriteBytes("batch_estimate.png", png, sizeof(png)) );
	ASSERT_EQ(512 * k_mb, POBatch::EstimateMemory("batch_estimate.png"));

	File::Delete("batch_estimate.png");
}

// Optimizes three files and can cancel after the first one
class BatchRun
{
public:
	POEngine m_engine;
	StringArray m_paths;
	bool m_cancelOnProgress;

	BatchRun(int jobCount) : m_cancelOnProgress(false)
	{
		Directory::Create("batch_tmp");
		m_paths.Add("batch_tmp/a.png");
		m_paths.Add("batch_tmp/b.png");
		m_paths.Add("batch_tmp/c.png");
		for(int i = 0; i < m_paths.GetSize(); ++i)
		{
			WriteBytes(m_paths[i], k_png, sizeof(k_png));
		}
		m_engine.WarmUp();
		m_engine.m_settings.jobCount = jobCount;
		m_engine.Progressing.Connect(this, &BatchRun::OnProgressing);
	}

	~BatchRun()
	{
		const char* names[] = { "a", "b", "c" };
		for(int i = 0; i < 3; ++i)
		{
			File::Delete(String("batch_tmp/") + names[i] + ".png");
			File::Delete(String("batch_tmp/_") + names[i] + ".png");
		}
		Directory::Delete("batch_tmp");
	}

	void OnProgressing(const POEngine::ProgressingArg&)
	{
		if( m_cancelOnProgress )
		{
			m_engine.RequestCancel();
		}
	}

	bool IsUntouched(int i) { return SizeOf(m_paths[i]) == static_cast<int64>(sizeof(k_png)); }
};

TEST(POBatch, OptimizesAllFiles)
{
	for(int jobCount = 0; jobCount <= 3; jobCount += 3)
	{
		BatchRun run(jobCount);
		ASSERT_TRUE( run.m_engine.OptimizeMultiFilesDisk(run.m_paths) );
		for(int i = 0; i < 3; ++i)
		{
			ASSERT_FALSE( run.IsUntouched(i) );
		}
	}
}

TEST(POBatch, CancelledBeforeStartLeavesFilesUntouched)
{
	for(int jobCount = 1; jobCount <= 3; jobCount += 2)
	{
		BatchRun run(jobCount);
		run.m_engine.RequestCancel();
		ASSERT_FALSE( run.m_engine.OptimizeMultiFilesDisk(run.m_paths) );
		for(int i = 0; i < 3; ++i)
		{
			ASSERT_TRUE( run.IsUntouched(i) );
		}
	}
}

TEST(POBatch, CancelDuringBatchFinishesCurrentFileOnly)
{
	BatchRun run(1);
	run.m_cancelOnProgress = true;
	ASSERT_FALSE( run.m_engine.OptimizeMultiFilesDisk(run.m_paths) );
	ASSERT_FALSE( run.IsUntouched(0) );
	ASSERT_TRUE( run.IsUntouched(1) );
	ASSERT_TRUE( run.IsUntouched(2) );

	run.m_cancelOnProgress = false;
	run.m_engine.ResetCancel();
	ASSERT_TRUE( run.m_engine.OptimizeMultiFilesDisk(run.m_paths) );
	ASSERT_FALSE( run.IsUntouched(2) );
}

TEST(POBatch, BackupKeepsOriginalAndNoTemporaryFileRemains)
{
	BatchRun run(1);
	run.m_engine.m_settings.backupOldPngFiles = true;
	for(int pass = 0; pass < 2; ++pass) // The second pass replaces the backups
	{
		const int64 sizeBefore = SizeOf(run.m_paths[0]);
		ASSERT_TRUE( run.m_engine.OptimizeMultiFilesDisk(run.m_paths) );
		ASSERT_EQ(sizeBefore, SizeOf("batch_tmp/_a.png"));
		ASSERT_EQ(-1, SizeOf("batch_tmp/a.png.po-tmp"));
		ASSERT_TRUE( SizeOf(run.m_paths[0]) > 0 );
	}
}

TEST(POBatch, FailedFileIsLeftInPlace)
{
	BatchRun run(1);
	run.m_engine.m_settings.backupOldPngFiles = true;
	ASSERT_TRUE( WriteBytes(run.m_paths[0], k_png, 20) ); // Truncated
	ASSERT_FALSE( run.m_engine.OptimizeMultiFilesDisk(run.m_paths) );
	ASSERT_EQ(20, SizeOf(run.m_paths[0]));
	ASSERT_EQ(-1, SizeOf("batch_tmp/_a.png"));
	ASSERT_EQ(-1, SizeOf("batch_tmp/a.png.po-tmp"));
}
