/*
 * Copyright 2012 Google Inc.
 * 
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 * 
 *      http://www.apache.org/licenses/LICENSE-2.0
 * 
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#ifndef __SYNTH_H
#define __SYNTH_H

#include <stdint.h>
#include <atomic>

#define LG_N 6
#define N (1 << LG_N)

#define SynthMemoryBarrier() std::atomic_thread_fence (std::memory_order_seq_cst)

template<typename T>
inline static T min(const T& a, const T& b) {
    return a < b ? a : b;
}

template<typename T>
inline static T max(const T& a, const T& b) {
    return a > b ? a : b;
}


#define QER(n,b) ( ((float)n)/(1<<b) )

// Zapada: sin registro de depuracion
#define TRACE(fmt, ...) ((void) 0)

#endif  // __SYNTH_H
