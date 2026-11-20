
add_executable( gtest_Logger gtest_Logger.cpp )
target_include_directories( gtest_Logger PRIVATE ${PROJECT_SOURCE_DIR}/source/Infras/Log )
target_link_libraries( gtest_Logger gtest QCNodeLogger QCNodeTestMockCLib )

install(TARGETS gtest_Logger DESTINATION bin)
