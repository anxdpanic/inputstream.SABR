find_package(GTest REQUIRED)
include(GoogleTest)

# One test program for the whole core library; each source file covers one module.
set(TEST_SOURCES
  demux/DemuxerTest.cpp
  demux/TrackBufferTest.cpp
  js/EngineTest.cpp
  media/CodecProfileTest.cpp
  mp4/BoxesTest.cpp
  mp4/ColourTest.cpp
  mp4/FragmentTest.cpp
  mp4/InitSegmentTest.cpp
  net/ReadBodyTest.cpp
  player/BandwidthEstimatorTest.cpp
  player/DownloaderTest.cpp
  player/PlaybackClockTest.cpp
  player/QualityChooserTest.cpp
  protobuf/ReaderTest.cpp
  protobuf/WriterTest.cpp
  sabr/ContextStoreTest.cpp
  sabr/ErrorTest.cpp
  sabr/FormatStateTest.cpp
  sabr/MessagesTest.cpp
  sabr/NResolverTest.cpp
  sabr/NSolverTest.cpp
  sabr/PlayerCacheTest.cpp
  sabr/PropertiesTest.cpp
  sabr/ReloadTest.cpp
  sabr/RequestTest.cpp
  sabr/SessionTest.cpp
  sabr/StreamFormatsTest.cpp
  ump/PartParserTest.cpp
  util/Base64Test.cpp
  util/GzipTest.cpp
  util/NParamTest.cpp
  util/PercentDecodeTest.cpp
  util/QueryTest.cpp
  util/RunWithStackTest.cpp
  webm/ClusterTest.cpp
  webm/ColourTest.cpp
  webm/EbmlTest.cpp
  webm/InitSegmentTest.cpp
)

add_executable(sabr_tests ${TEST_SOURCES})
target_include_directories(sabr_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(sabr_tests PRIVATE sabr_core GTest::GTest GTest::Main)
gtest_discover_tests(sabr_tests)
