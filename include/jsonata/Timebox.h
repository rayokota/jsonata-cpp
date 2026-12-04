/**
 * jsonata-cpp is the JSONata C++ reference port
 *
 * Copyright Dashjoin GmbH. https://dashjoin.com
 * Copyright Robert Yokota
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *    http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
#pragma once

#include <any>
#include <chrono>
#include <functional>
#include <optional>

namespace jsonata {

// Forward declarations
class Frame;

/**
 * Configure max runtime / max recursion depth.
 * See Frame.setRuntimeBounds - usually not used directly
 *
 * The start time and the depth are tracked per evaluation: Jsonata::evaluate
 * starts a new evaluation (see Timebox::Scope) when it begins and restores the
 * enclosing one when it ends, so a reused expression measures each evaluation
 * from its own start, and an evaluation that throws leaves no depth behind for
 * the next one. The state is kept per thread, so concurrent evaluations of the
 * same expression do not interfere with each other.
 */
class Timebox {
  private:
    std::optional<int64_t> timeout_;   // timeout in milliseconds (unset: no limit)
    std::optional<int64_t> maxDepth_;  // max recursion depth (unset: no limit)

  public:
    /**
     * State of one evaluation
     */
    struct State {
        std::chrono::steady_clock::time_point startTime =
            std::chrono::steady_clock::now();
        int64_t depth = 0;
    };

    /**
     * Starts a new evaluation for the given timebox (if any) and restores the
     * enclosing evaluation on destruction.
     */
    class Scope {
      public:
        explicit Scope(Timebox* timebox);
        ~Scope();
        Scope(const Scope&) = delete;
        Scope& operator=(const Scope&) = delete;

      private:
        Timebox* timebox_;
        std::optional<State> prev_;
    };

    /**
     * Protect the process from a runaway expression
     * i.e. Infinite loop (tail recursion), or excessive stack growth
     *
     * Default timeout: 5000ms, default max depth: 100
     */
    Timebox(Frame& expr);

    /**
     * Protect the process from a runaway expression
     * with custom timeout and/or max depth. Either bound may be left unset
     * (std::nullopt) to leave that guardrail disabled.
     */
    Timebox(Frame& expr, std::optional<int64_t> timeout,
            std::optional<int64_t> maxDepth);

    // Returns the runtime bounds set on the given frame or its nearest
    // ancestor that has any, or nullptr
    static Timebox* find(const Frame& env);

    // Getters
    std::optional<int64_t> getTimeout() const { return timeout_; }
    std::optional<int64_t> getMaxDepth() const { return maxDepth_; }
    // Depth of the current evaluation on this thread
    int64_t getCurrentDepth() const;
    // Whether an evaluation with these bounds is in progress on this thread
    bool isActive() const;

    // Runtime check method
    void checkRunaway();

    // Callback handlers (called by Frame during evaluation)
    void onEvaluateEntry();
    void onEvaluateExit();

    // Starts a new evaluation on this thread, returning the state of any
    // enclosing evaluation to pass to restore()
    std::optional<State> start();
    // Ends an evaluation on this thread, restoring the state from start()
    void restore(std::optional<State> prev);

  private:
    void initialize(Frame& expr);
    // State of the current evaluation on this thread
    State& state();
};

}  // namespace jsonata
