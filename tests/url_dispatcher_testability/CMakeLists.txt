execute_process(COMMAND python3 -c "from distutils.sysconfig import get_python_lib; print(get_python_lib())"
    OUTPUT_VARIABLE PYTHON_PACKAGE_DIR OUTPUT_STRIP_TRAILING_WHITESPACE)

configure_file(
  test_fake_dispatcher.py.in
  test_fake_dispatcher.py
  )

install(FILES fixture_setup.py fake_dispatcher.py
    DESTINATION ${PYTHON_PACKAGE_DIR}/lomiri_url_dispatcher_testability
)

add_test(NAME fake-dispatcher COMMAND dbus-test-runner --task python3 -p -m -p unittest -p test_fake_dispatcher)
set_tests_properties(fake-dispatcher PROPERTIES ENVIRONMENT "PYTHONPATH=${CMAKE_CURRENT_SOURCE_DIR}/..")
