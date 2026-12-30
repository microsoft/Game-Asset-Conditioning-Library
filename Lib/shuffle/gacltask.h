//-------------------------------------------------------------------------------------
// gacltask.h
//
// Game Asset Conditioning Library - Microsoft toolkit for game asset compression
//
// Copyright (c) Microsoft Corporation.
// Licensed under the MIT License.
//
//-------------------------------------------------------------------------------------

#pragma once

#include "shuffle.h"

#include <memory>
#include <thread>
#include <tuple>
#include <type_traits>
#include <utility>

// Work an encoder runs concurrently with the code that starts it, with the part of std::thread's interface the encoders use:
// constructing one starts the function, join() waits for it.  The function runs through the host's task routines
// (GACL_Task_LaunchRoutine and GACL_Task_WaitRoutine) when both are installed, and on a std::thread of its own otherwise.  Its
// arguments are copied as std::thread copies them, so std::ref passes a reference.  Unlike a std::thread, a task still joinable
// when it is destroyed or assigned to is joined first.
class GaclTask
{
public:
    GaclTask() noexcept = default;

    template <class Function, class... Args, class = std::enable_if_t<!std::is_same_v<std::decay_t<Function>, GaclTask>>>
    explicit GaclTask(Function&& function, Args&&... args)
    {
        const PGACL_TASK_LAUNCHROUTINE launch = GACL_Task_LaunchRoutine;
        const PGACL_TASK_WAITROUTINE wait = GACL_Task_WaitRoutine;
        if (launch == nullptr || wait == nullptr)
        {
            m_thread = std::thread(std::forward<Function>(function), std::forward<Args>(args)...);
            return;
        }

        auto call = [f = std::decay_t<Function>(std::forward<Function>(function)),
            a = std::tuple<std::decay_t<Args>...>(std::forward<Args>(args)...)]() mutable
            {
                std::apply(std::move(f), std::move(a));
            };
        m_body = std::make_unique<Body<decltype(call)>>(std::move(call));
        m_task = launch(&Run, m_body.get());
        if (m_task != nullptr)
        {
            m_wait = wait;
        }
        else
        {
            // the host declined the task: run it here
            Run(m_body.get());
            m_body.reset();
        }
    }

    GaclTask(GaclTask&& other) noexcept
    {
        swap(other);
    }

    GaclTask& operator=(GaclTask&& other) noexcept
    {
        if (this != &other)
        {
            join();
            swap(other);
        }
        return *this;
    }

    GaclTask(const GaclTask&) = delete;
    GaclTask& operator=(const GaclTask&) = delete;

    ~GaclTask()
    {
        join();
    }

    bool joinable() const noexcept
    {
        return m_task != nullptr || m_thread.joinable();
    }

    void join()
    {
        if (m_task != nullptr)
        {
            m_wait(m_task);
            m_task = nullptr;
            m_wait = nullptr;
            m_body.reset();
        }
        else if (m_thread.joinable())
        {
            m_thread.join();
        }
    }

    void swap(GaclTask& other) noexcept
    {
        m_thread.swap(other.m_thread);
        m_body.swap(other.m_body);
        std::swap(m_task, other.m_task);
        std::swap(m_wait, other.m_wait);
    }

private:
    struct BodyBase
    {
        virtual ~BodyBase() = default;
        virtual void Invoke() = 0;
    };

    template <class Call>
    struct Body final : BodyBase
    {
        explicit Body(Call&& call) : m_call(std::move(call)) {}
        void Invoke() override { m_call(); }
        Call m_call;
    };

    // noexcept, so an exception escaping the function terminates the process as it would on a std::thread, rather than
    // unwinding through the host's task system
    static void Run(void* body) noexcept
    {
        static_cast<BodyBase*>(body)->Invoke();
    }

    std::thread m_thread;
    std::unique_ptr<BodyBase> m_body;           // the function and its arguments, while a host task runs them
    void* m_task = nullptr;                     // the host's task (nullptr: none launched, or joined)
    PGACL_TASK_WAITROUTINE m_wait = nullptr;    // the wait routine m_task was launched with
};
