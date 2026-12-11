/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "RunWithStack.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <pthread.h>
#endif

namespace sabr::util
{

namespace
{

#ifdef _WIN32
DWORD WINAPI RunJob(LPVOID job)
{
  (*static_cast<const std::function<void()>*>(job))();
  return 0;
}
#else
void* RunJob(void* job)
{
  (*static_cast<const std::function<void()>*>(job))();
  return nullptr;
}
#endif

} // namespace

bool RunWithStack(size_t stackBytes, const std::function<void()>& job)
{
  void* argument = const_cast<std::function<void()>*>(&job);
#ifdef _WIN32
  HANDLE thread = CreateThread(nullptr, stackBytes, &RunJob, argument,
                               STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
  if (!thread)
    return false;
  WaitForSingleObject(thread, INFINITE);
  CloseHandle(thread);
  return true;
#else
  pthread_attr_t attributes;
  if (pthread_attr_init(&attributes) != 0)
    return false;
  pthread_t thread;
  const bool started = pthread_attr_setstacksize(&attributes, stackBytes) == 0 &&
                       pthread_create(&thread, &attributes, &RunJob, argument) == 0;
  pthread_attr_destroy(&attributes);
  if (started)
    pthread_join(thread, nullptr);
  return started;
#endif
}

} // namespace sabr::util
