/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#include "Downloader.h"

namespace sabr::player
{

namespace
{
constexpr int MAX_RETRIES = 3;
constexpr std::chrono::milliseconds TRACK_POLL{50};
} // namespace

Downloader::Downloader(Session& session, demux::Demuxer& demuxer, DownloaderTiming timing)
  : m_session(session), m_demuxer(demuxer), m_timing(timing)
{
}

Downloader::~Downloader()
{
  Stop();
}

void Downloader::Start()
{
  m_stop = false;
  m_retries = 0;
  m_thread = std::thread(&Downloader::Run, this);
}

void Downloader::Stop()
{
  {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_stop = true;
  }
  m_wake.notify_all();
  if (m_thread.joinable())
    m_thread.join();
}

void Downloader::Seek(int64_t timeMs)
{
  Stop();
  m_session.Seek(timeMs);
  m_demuxer.Clear();
  m_playerTimeMs = timeMs;
  Start();
}

void Downloader::SetPlayerTime(int64_t timeMs)
{
  m_playerTimeMs = timeMs;
  m_session.SetPlayerTime(timeMs);
}

bool Downloader::WaitForTracks(std::chrono::milliseconds timeout)
{
  const auto deadline = std::chrono::steady_clock::now() + timeout;
  while (!m_demuxer.HasTracks())
  {
    if (Failed() || std::chrono::steady_clock::now() >= deadline)
      return false;
    std::this_thread::sleep_for(TRACK_POLL);
  }
  return true;
}

bool Downloader::Failed() const
{
  std::lock_guard<std::mutex> lock(m_mutex);
  return !m_error.empty();
}

std::string Downloader::Error() const
{
  std::lock_guard<std::mutex> lock(m_mutex);
  return m_error;
}

void Downloader::Run()
{
  while (!m_stop)
  {
    if (m_session.Finished())
      return Finish("");
    if (!NeedsMore())
    {
      Pause(m_timing.idlePause);
      continue;
    }
    if (!HandleResult(m_session.Fetch(m_demuxer)))
      return;
    m_durationMs = m_session.DurationMs();
    if (m_demuxer.Failed())
      return Finish(m_demuxer.Error());
    Pause(std::chrono::milliseconds(m_session.BackoffMs()));
  }
}

bool Downloader::NeedsMore() const
{
  return m_session.BufferedEndMs() < m_playerTimeMs + m_session.TargetReadaheadMs();
}

/*! Whether to keep going after a request; on giving up it has finished the download. */
bool Downloader::HandleResult(FetchResult result)
{
  if (result == FetchResult::OK)
  {
    m_retries = 0;
    return true;
  }
  if (result == FetchResult::RETRY && ++m_retries <= MAX_RETRIES)
  {
    Pause(m_timing.retryPause * m_retries);
    return true;
  }
  Finish(m_session.Error());
  return false;
}

/*! Waits, waking early on Stop(); false when stopping. */
bool Downloader::Pause(std::chrono::milliseconds duration)
{
  if (duration.count() <= 0)
    return !m_stop;
  std::unique_lock<std::mutex> lock(m_mutex);
  m_wake.wait_for(lock, duration, [this] { return m_stop.load(); });
  return !m_stop;
}

void Downloader::Finish(const std::string& error)
{
  {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_error = error;
  }
  m_demuxer.SetEnded();
}

} // namespace sabr::player
