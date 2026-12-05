#include <gtest/gtest.h>
#include "EventDispatcher/Dispatcher.h"
#include "EventDispatcher/Events/WindowEvent.h"
#include "EventDispatcher/Events/MouseEvent.h"
#include "MemoryProfiler.h"

class AdvancedDispatcherTest : public testing::Test
{
public:
	int callCount = 0;

	bool HandlerOne(WindowClosedEvent& e) {
		callCount++;
		return true;
	}

	bool HandlerTwo(WindowClosedEvent& e) {
		callCount++;
		return true;
	}
};

TEST_F(AdvancedDispatcherTest, EventGhostingPrevention)
{
	WindowClosedEvent e;
	EventDispatcher dispatcher(e);

	dispatcher.DispatchEvent<WindowClosedEvent>([this](auto& e) { return HandlerOne(e); });
	dispatcher.DispatchEvent<WindowClosedEvent>([this](auto& e) { return HandlerTwo(e); });

	EXPECT_EQ(callCount, 1);
	EXPECT_TRUE(e.Handled);
}

using DispatcherDeathTest = AdvancedDispatcherTest;

TEST_F(DispatcherDeathTest, EmptyFunctionRejection)
{
	WindowClosedEvent e;
	EventDispatcher dispatcher(e);

	std::function<bool(WindowClosedEvent&)> emptyFunc = nullptr;

	EXPECT_DEATH({
		dispatcher.DispatchEvent<WindowClosedEvent>(emptyFunc);
		}, "Cannot dispatch to an empty callable!");
}

TEST_F(DispatcherDeathTest, NullFunctionPointerRejection)
{
	WindowClosedEvent e;
	EventDispatcher dispatcher(e);

	bool (*nullHandler)(WindowClosedEvent&) = nullptr;

	EXPECT_DEATH({
		dispatcher.DispatchEvent<WindowClosedEvent>(nullHandler);
		}, "Cannot dispatch to an empty callable!");
}

TEST_F(AdvancedDispatcherTest, LargeCaptureDispatchDoesNotAllocate)
{
	// 128 bytes of captured state - larger than the small-buffer storage of any std::function implementation.
	struct Payload { std::array<uint64_t, 16> Data{}; };
	Payload payload;
	payload.Data[0] = 1;

	WindowClosedEvent e;
	EventDispatcher dispatcher(e);

	const uint32_t allocationsBefore = s_Metrics.TotalAllocated;

	dispatcher.DispatchEvent<WindowClosedEvent>([this, payload](WindowClosedEvent&) {
		callCount += static_cast<int>(payload.Data[0]);
		return true;
		});

	const uint32_t heapAllocations = s_Metrics.TotalAllocated - allocationsBefore;

	EXPECT_EQ(heapAllocations, 0u);
	EXPECT_EQ(callCount, 1);
}



class AdvancedQueueTest : public testing::Test
{
protected:
	EventQueue queue;
	int processedEvents = 0;
};

TEST_F(AdvancedQueueTest, IteratorInvalidationReentrancy)
{
	queue.QueueEvent<WindowClosedEvent>();

	queue.ExecuteQueuedEvents([this](Event& e) {
		processedEvents++;

		// Simulate a listener queuing a new event while in the middle of the execute loop
		if (e.GetEventType() == EventType::WindowClosed) {
			queue.QueueEvent<MouseMovedEvent>(0, 0);
		}
		});

	EXPECT_EQ(processedEvents, 1);

	queue.ExecuteQueuedEvents([this](Event& e) {
		processedEvents++;
		});

	EXPECT_EQ(processedEvents, 2);
}

TEST_F(AdvancedQueueTest, HighVolumeStressTest)
{
	const int EVENT_COUNT = 10000;
	int executionCount = 0;

	// The queue must be sized for the whole burst - an undersized queue drops the excess events
	EventQueue stressQueue(2 * 1024 * 1024, EVENT_COUNT);

	for (int i = 0; i < EVENT_COUNT; i++)
	{
		stressQueue.QueueEvent<MouseMovedEvent>(i, i);
	}

	WindowClosedEvent syncEvent;
	EventDispatcher syncDispatcher(syncEvent);

	for (int i = 0; i < 500; i++)
	{
		syncDispatcher.DispatchEvent<WindowClosedEvent>([](WindowClosedEvent& e) { return true; });
		syncEvent.Handled = false; // We have to reset the flag so the next loop iteration can process it again
	}

	stressQueue.ExecuteQueuedEvents([&executionCount](Event& e) {
		executionCount++;
		});

	EXPECT_EQ(executionCount, EVENT_COUNT);
	EXPECT_EQ(stressQueue.GetDroppedEventCount(), 0u);
}

TEST_F(AdvancedQueueTest, AllocatorExhaustionDropsEvent)
{
	// An 8-byte arena cannot hold a MouseMovedEvent, so the allocation fails and the event must be dropped
	EventQueue tinyQueue(8);

	EXPECT_FALSE(tinyQueue.QueueEvent<MouseMovedEvent>(150, 250));
	EXPECT_EQ(tinyQueue.GetDroppedEventCount(), 1u);

	int executedEvents = 0;
	tinyQueue.ExecuteQueuedEvents([&executedEvents](Event& e) { executedEvents++; });

	EXPECT_EQ(executedEvents, 0);
}

TEST(LinearAllocatorTest, ReturnsNullWhenExhausted)
{
	LinearAllocator allocator(8);

	// The first allocation fills the arena exactly...
	EXPECT_NE(allocator.Allocate(8, 1), nullptr);
	// ...so any further request must be refused without asserting.
	EXPECT_EQ(allocator.Allocate(1, 1), nullptr);
	EXPECT_EQ(allocator.GetUsedMemory(), 8u);

	// After a reset the whole arena is available again.
	allocator.Reset();
	EXPECT_NE(allocator.Allocate(8, 1), nullptr);
}