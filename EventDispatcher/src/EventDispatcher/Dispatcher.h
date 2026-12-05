#pragma once

#include "Events/Event.h"
#include "Memory/EventAllocator.h"

#include <atomic>

namespace Detail
{
	template<typename>
	inline constexpr bool IsStdFunction = false;

	template<typename Signature>
	inline constexpr bool IsStdFunction<std::function<Signature>> = true;

	// Returns true only for callables that are able to be "empty": function pointers and std::function.
	template<typename F>
	constexpr bool IsNullCallable(const F& func)
	{
		using Decayed = std::decay_t<F>;
		if constexpr (std::is_pointer_v<Decayed> || IsStdFunction<Decayed>)
			return func == nullptr;
		else
			return false;
	}
}

class EventDispatcher
{
public:
	EventDispatcher(Event& event) : m_Event(event) {}

	template<typename T, typename F>
	bool DispatchEvent(F&& func)
	{
		static_assert(std::is_invocable_r_v<bool, F&, T&>, "Event handler must be callable as bool(T&)");
		assert(!Detail::IsNullCallable(func) && "Cannot dispatch to an empty callable!");
		if (m_Event.Handled || m_Event.GetEventType() != T::GetStaticType())
			return false;
		m_Event.Handled |= std::invoke(std::forward<F>(func), static_cast<T&>(m_Event));
		return true;
	}

protected:
	Event& m_Event;
};

class EventQueue
{
public:
	EventQueue(size_t bufferSizeBytes = 2 * 1024 * 1024, size_t maxEventsPerFrame = 1000)
		: m_Allocators{ LinearAllocator(bufferSizeBytes), LinearAllocator(bufferSizeBytes) }
	{
		m_Buffers[0].reserve(maxEventsPerFrame);
		m_Buffers[1].reserve(maxEventsPerFrame);
		//We need to ensure that the ExecuteQueuedEvents is only executed on the main thread, as it's not thread safe to ensure performance and stability
		m_MainThreadId = std::this_thread::get_id();
	}

	~EventQueue() = default;

	// Queues an event to be executed on the next ExecuteQueuedEvents call. In case the frame's event capacity or
	// memory budget is used up, the event is dropped and counted instead of reallocating or crashing.
	// Returns whether the event was queued.
	template<typename T, typename... Args>
	bool QueueEvent(Args&&... args)
	{
		std::lock_guard<std::mutex> lock(m_QueueMutex);
		std::vector<EventPtr>& writeBuffer = m_Buffers[m_WriteIndex];

		// The buffers are reserved up-front, and pushing past their capacity would make the vector reallocate.
		if (writeBuffer.size() == writeBuffer.capacity())
		{
			m_DroppedEvents.fetch_add(1, std::memory_order_relaxed);
			return false;
		}

		// Construct the event in the active write buffer using the custom allocator.
		EventPtr event = EventFactory::Create<T>(m_Allocators[m_WriteIndex], std::forward<Args>(args)...);
		if (!event)
		{
			m_DroppedEvents.fetch_add(1, std::memory_order_relaxed);
			return false;
		}

		writeBuffer.push_back(std::move(event));
		return true;
	}

	size_t GetDroppedEventCount() const { return m_DroppedEvents.load(std::memory_order_relaxed); }

	template<typename F>
	void ExecuteQueuedEvents(F&& eventHandler)
	{
		static_assert(std::is_invocable_v<F&, Event&>, "Queue handler must be callable as void(Event&)");
		assert(!Detail::IsNullCallable(eventHandler) && "Cannot execute queued events with an empty callable!");
		assert(std::this_thread::get_id() == m_MainThreadId && "Only the main thread can execute events!");
		int readIndex = m_WriteIndex;

		// We need to lock the queue mutex here to ensure that we safely swap the write buffer index without any race conditions, as other threads may still be queuing events.
		{
			std::lock_guard<std::mutex> lock(m_QueueMutex);
			readIndex = m_WriteIndex;
			// O(1) memory swap, where we switch the write buffer to the other index in an extremely performant manner.
			m_WriteIndex = (m_WriteIndex + 1) % 2;
		}

		for (auto& event : m_Buffers[readIndex])
		{
			std::invoke(eventHandler, *event);
		}

		// Ensure the read buffer is cleared after processing to avoid memory leaks and prepare for the next cycle.
		m_Buffers[readIndex].clear();
		m_Allocators[readIndex].Reset();
	}
protected:
	std::array<LinearAllocator, 2> m_Allocators;
	std::array<std::vector<EventPtr>, 2> m_Buffers;
	int m_WriteIndex = 0;
	std::mutex m_QueueMutex;
	std::thread::id m_MainThreadId;
	std::atomic<size_t> m_DroppedEvents = 0;
};