/*
 *  Copyright (C) 2026 inputstream.sabr
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE for more information.
 */

#pragma once

#include "demux/Demuxer.h"
#include "sabr/Session.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>

namespace sabr::player
{

/*! \brief How long the Downloader pauses; the tests shorten these. */
struct DownloaderTiming
{
  /*! The pause before the first retry of a failed request; later retries wait longer. */
  std::chrono::milliseconds retryPause{1000};
  /*! The pause between checks while enough is held. */
  std::chrono::milliseconds idlePause{250};
};

/*!
 * \brief Runs a Session on its own thread, keeping the Demuxer fed ahead of playback.
 *
 * It requests while what is held reaches less than the server's readahead target past the player time,
 * waits the backoff the server asks for, retries failed requests a few times with growing pauses, and
 * stops for good on a fatal error, a segment that can't be read, or the end of the video. When it stops
 * it marks the Demuxer ended, so Kodi drains what is queued and ends playback.
 */
class Downloader
{
public:
  Downloader(Session& session, demux::Demuxer& demuxer, DownloaderTiming timing = {});
  ~Downloader();

  void Start();
  void Stop();

  /*! \brief Moves playback: stops downloading, forgets what is held and queued, starts again at timeMs. */
  void Seek(int64_t timeMs);

  /*! \brief Where playback is now, from the packets Kodi took. */
  void SetPlayerTime(int64_t timeMs);

  /*! \brief Waits until both streams' tracks are known; false on failure or timeout. */
  bool WaitForTracks(std::chrono::milliseconds timeout);

  /*! \brief The video's length, once the formats' metadata arrived; 0 before. */
  int64_t DurationMs() const { return m_durationMs; }

  bool Failed() const;
  std::string Error() const;

private:
  void Run();
  bool NeedsMore() const;
  bool HandleResult(FetchResult result);
  bool Pause(std::chrono::milliseconds duration);
  void Finish(const std::string& error);

  Session& m_session;
  demux::Demuxer& m_demuxer;
  DownloaderTiming m_timing;
  std::thread m_thread;
  std::atomic<bool> m_stop{false};
  std::atomic<int64_t> m_playerTimeMs{0};
  std::atomic<int64_t> m_durationMs{0};
  int m_retries = 0;
  std::string m_error;
  mutable std::mutex m_mutex;
  std::condition_variable m_wake;
};

} // namespace sabr::player
