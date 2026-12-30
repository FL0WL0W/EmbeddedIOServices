#include "stdint.h"
#include "CallBack.h"
#include <cstddef>
#include "CircularBuffer.h"

#ifndef ITIMERSERVICE_H
#define ITIMERSERVICE_H
namespace EmbeddedIOServices
{
	typedef uint32_t tick_t;

	/**
	 * @brief Structure that contains the details of the Task and contains the CallBack function
	 */
	struct Task
	{
		public:
		//// function containing the CallBack that will be executed at ScheduledTick
		callback_t CallBack;
		//// The tick when the Task will be executed. Only valid when scheduled or during callback.
		tick_t ScheduledTick;
		//// The tick when the Task was executed
		volatile tick_t ExecutedTick;
		//// Whether or not the task is scheduled
		volatile bool Scheduled : 1;
		//// Whether or not to delete the task after the CallBack is executed
		const bool DeleteAfterExecution : 1;

		//// Creates a task from a callback with explicit direction on wether or not to delete the task after it has been executed.
		Task(callback_t callBack, bool deleteAfterExecution) : 
			CallBack(callBack),
			ScheduledTick(0),
			ExecutedTick(0),
			Scheduled(false),
			DeleteAfterExecution(deleteAfterExecution)
		{ }

		//// Creates a task from a callback. Implicitly assumes that task will not be deleted after being executed.
		Task(callback_t callBack) : 
			Task(callBack, false)
		{ }

		// Pending updates and the timer queue both refer to this task by address.
		Task(const Task &) = delete;
		Task &operator=(const Task &) = delete;

	private:
		friend class ITimerService;
		Task *_previous = nullptr;
		Task *_next = nullptr;
	};

	class ITimerService
	{
	private:
		//// the latency it takes between when a task is scheduled and what is sent to the timer
		uint16_t _latency = 0;
		//// the minimum time it takes to execute a task after scheduling
		uint16_t _minTick = 0;

		// Only the timer interrupt changes the deadline-ordered list.
		Task *_firstTask = nullptr;
		Task *_lastTask = nullptr;

		void Unlink(Task *task);
		void Schedule(Task *task, tick_t tick);
		void ExecuteAwaitingTasks();

	protected:
		// Inspect only while timer interrupts are stopped.
		std::size_t PendingTaskCount() const
		{
			std::size_t count = 0;
			for (const Task *task = _firstTask; task; task = task->_next)
				++count;
			return count;
		}

		struct TaskUpdate
		{
			Task *task;
			tick_t tick;
		};

		CircularBuffer<TaskUpdate, 8> _taskUpdateBuffer;

		/**
		 * @brief This should be implemented by the child abstraction to set the timer execution tick.
		 * When the timer reaches the tick specified, ReturnCallBack should be called.
		 * @see ReturnCallBack
		 */
		virtual void ScheduleCallBack(const tick_t tick) = 0;

		/**
		 * @brief This should be called by the child abstraction when the timer reaches the tick specified
		 * in protected method ScheduleCallBack.
		 * @see ScheduleCallBack
		 */
		void ReturnCallBack();

	public:		
		/**
		 * @brief Used to calibrate the latency and the minimum number of ticks that a task can be scheduled in advance.
		 * This should be called after interrupts are enabled.
		 */
		virtual void Calibrate();

		/**
		 * @brief This should be implemented by the child abstraction and should return the current tick
		 * @return tick_t of the current tick
		 */
		virtual tick_t GetTick() = 0;
		
		/**
		 * @brief This should be implemented by the child abstraction and should return the number of
		 * ticks per second (frequency) that the tick increments.
		 * @return tick_t of the number of ticks per second
		 */
		virtual tick_t GetTicksPerSecond() = 0;

		/**
		 * @brief Schedules a callback to be called at the specified tick. This callback is non recurring.
		 * Callback cannot be unscheduled or rescheduled.
		 * @param callBack The callback function
		 * @param tick The tick where the callback function should be executed
		 */
		void ScheduleCallBack(callback_t, tick_t);

		/**
		 * @brief Schedules a task to be called at the specified tick. Tasks are non recurring and will be 
		 * deleted if DeleteAfterExecution is set durring the creation of the task. Tasks may be unscheduled 
		 * by calling the UnScheduleTask method or may be rescheduled by calling this method again.
		 * A task must stay at the same address and belong to one timer until
		 * execution or cancellation and all queued updates have completed.
		 * @param task pointer to the task to be scheduled
		 * @param tick The tick where task should be executed
		 */
		void ScheduleTask(Task *, tick_t);

		/**
		 * @brief Unschedules a task. Tasks may be rescheduled by calling the ScheduleTask method.
		 * @param task pointer to the task to be unscheduled
		 */
		void UnScheduleTask(Task *);
	
		/**
		 * @brief This function is to compare if one tick is less than another in terms of its execution time.
		 * For example, 4294967200 is less than 10
		 * @param i tick of first value
		 * @param j tick of second value
		 * @return bool. True if i is less than j.
		 */
		constexpr static bool TickLessThanTick(const tick_t i, const tick_t j)
		{
			return (i - j) & (static_cast<tick_t>(1)<<(sizeof(tick_t) * 8 - 1));
		}

		/**
		 * @brief This function is the same as TickLessThanTick, but also checks if they are equal
		 * @param i tick of first value
		 * @param j tick of second value
		 * @return bool. True if i is less than or equal to j.
		 */
		constexpr static bool TickLessThanEqualToTick(const tick_t i, const tick_t j)
		{
			return !TickLessThanTick(j, i);
		}
	};
}
#endif
