// Copyright (c) 2026 Retro-reing <retro@nextwired.com>
#pragma once

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <thread>
#include <type_traits>
#include <vector>

// Zero-allocation persistent 4-lane worker pool tuned for octa-core ARM64 SoCs (e.g. 4x Kryo 260 Gold cores).
// Splits scanline ranges across the calling thread + 3 background worker threads with zero spin-wait when idle.
class X68kVideoPool
{
public:
	static X68kVideoPool& Instance()
	{
		static X68kVideoPool pool;
		return pool;
	}

	template <typename Fn>
	static void ParallelFor(int startY, int endYInclusive, int minRowsForParallel, Fn&& fn)
	{
		const int totalRows = endYInclusive - startY + 1;
		if (totalRows <= 0)
			return;
		if (totalRows < minRowsForParallel)
		{
			fn(startY, endYInclusive);
			return;
		}
		using FnType = std::remove_reference_t<Fn>;
		auto thunk = [](const void* ctx, int y0, int y1) {
			(*const_cast<FnType*>(static_cast<const FnType*>(ctx)))(y0, y1);
		};
		Instance().RunSlices(startY, totalRows, thunk, &fn);
	}

private:
	using ThunkFn = void (*)(const void*, int, int);

	X68kVideoPool()
	{
		unsigned hw = std::thread::hardware_concurrency();
		int totalLanes = std::clamp<int>(hw > 0 ? static_cast<int>(hw) : 4, 2, 4);
		numWorkers = totalLanes - 1;
		workers.reserve(static_cast<size_t>(numWorkers));
		for (int i = 0; i < numWorkers; ++i)
		{
			workers.emplace_back([this, i]() { WorkerLoop(i + 1); });
		}
	}

	~X68kVideoPool()
	{
		{
			std::lock_guard<std::mutex> lock(mtx);
			stopping = true;
			++generation;
		}
		cvWork.notify_all();
		for (auto& t : workers)
		{
			if (t.joinable())
				t.join();
		}
	}

	void RunSlices(int startY, int totalRows, ThunkFn thunk, const void* ctx)
	{
		const int lanes = numWorkers + 1;
		{
			std::lock_guard<std::mutex> lock(mtx);
			curStartY = startY;
			curTotalRows = totalRows;
			curLanes = lanes;
			curThunk = thunk;
			curCtx = ctx;
			pendingWorkers.store(numWorkers, std::memory_order_release);
			++generation;
		}
		cvWork.notify_all();

		// Lane 0 runs directly on the calling thread
		const int y0 = startY;
		const int y1 = startY + (totalRows * 1) / lanes - 1;
		if (y1 >= y0)
			thunk(ctx, y0, y1);

		// Wait for worker lanes 1..numWorkers
		if (pendingWorkers.load(std::memory_order_acquire) > 0)
		{
			std::unique_lock<std::mutex> lock(mtx);
			cvDone.wait(lock, [this]() {
				return pendingWorkers.load(std::memory_order_acquire) == 0;
			});
		}
	}

	void WorkerLoop(int laneIndex)
	{
		uint64_t seenGen = 0;
		for (;;)
		{
			int sY = 0;
			int tot = 0;
			int lanes = 1;
			ThunkFn thunk = nullptr;
			const void* ctx = nullptr;

			{
				std::unique_lock<std::mutex> lock(mtx);
				cvWork.wait(lock, [this, seenGen]() {
					return stopping || generation != seenGen;
				});
				if (stopping)
					return;
				seenGen = generation;
				sY = curStartY;
				tot = curTotalRows;
				lanes = curLanes;
				thunk = curThunk;
				ctx = curCtx;
			}

			const int y0 = sY + (tot * laneIndex) / lanes;
			const int y1 = sY + (tot * (laneIndex + 1)) / lanes - 1;
			if (y1 >= y0 && thunk)
				thunk(ctx, y0, y1);

			if (pendingWorkers.fetch_sub(1, std::memory_order_acq_rel) == 1)
			{
				std::lock_guard<std::mutex> lock(mtx);
				cvDone.notify_one();
			}
		}
	}

	int numWorkers = 0;
	std::vector<std::thread> workers;
	std::mutex mtx;
	std::condition_variable cvWork;
	std::condition_variable cvDone;
	uint64_t generation = 0;
	bool stopping = false;

	int curStartY = 0;
	int curTotalRows = 0;
	int curLanes = 1;
	ThunkFn curThunk = nullptr;
	const void* curCtx = nullptr;
	std::atomic<int> pendingWorkers{ 0 };
};
