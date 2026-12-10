find_package(GTest REQUIRED)
include(GoogleTest)

# One test program for the whole core library; each source file covers one module.
set(TEST_SOURCES
  mp4/BoxesTest.cpp
  mp4/FragmentTest.cpp
  mp4/InitSegmentTest.cpp
  protobuf/ReaderTest.cpp
  protobuf/WriterTest.cpp
  sabr/ContextStoreTest.cpp
  sabr/FormatStateTest.cpp
  sabr/MessagesTest.cpp
  sabr/PropertiesTest.cpp
  sabr/RequestTest.cpp
  sabr/SessionTest.cpp
  ump/PartParserTest.cpp
  util/Base64Test.cpp
)

add_executable(sabr_tests ${TEST_SOURCES})
target_link_libraries(sabr_tests PRIVATE sabr_core GTest::GTest GTest::Main)
gtest_discover_tests(sabr_tests)
