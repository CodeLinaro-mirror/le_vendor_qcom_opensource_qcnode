
set( THREAD_LIBRARIES )
if( NOT "${CMAKE_SYSTEM_NAME}" STREQUAL "QNX" )
    list( APPEND THREAD_LIBRARIES pthread )
endif()

# Build all Common container tests into one executable. Each source provides
# its own main() unless GTEST_QCNODE is defined; QCQueue supplies the single
# main() retained by the combined target.
set( QC_COMMON_SOURCES
    gtest_QCQueue.cpp
    gtest_QCVector.cpp
    gtest_QCList.cpp
    gtest_QCThreadSafeQueue.cpp
    gtest_QCThreadSafeVector.cpp
    gtest_QCThreadSafeList.cpp
    gtest_QCString.cpp
    gtest_QCMap.cpp
    gtest_QCThreadSafeMap.cpp )

add_executable( gtest_QCCommon ${QC_COMMON_SOURCES} )

set_source_files_properties(
    gtest_QCVector.cpp
    gtest_QCList.cpp
    gtest_QCThreadSafeQueue.cpp
    gtest_QCThreadSafeVector.cpp
    gtest_QCThreadSafeList.cpp
    gtest_QCString.cpp
    gtest_QCMap.cpp
    gtest_QCThreadSafeMap.cpp
    PROPERTIES COMPILE_DEFINITIONS GTEST_QCNODE )

target_link_libraries( gtest_QCCommon gtest QCNodeLogger ${THREAD_LIBRARIES} )
install( TARGETS gtest_QCCommon DESTINATION bin )
