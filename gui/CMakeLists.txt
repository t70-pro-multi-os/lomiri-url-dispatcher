include(FindGettext)

if(ENABLE_QT6)
  set(QT_VERSION_MAJOR 6)
else()
  set(QT_VERSION_MAJOR 5)
endif()

find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Gui Qml Quick)

install(FILES
	qml${QT_VERSION_MAJOR}/bad-url.qml
	qml${QT_VERSION_MAJOR}/lomiri-url-dispatcher-gui.qml
	lomiri-url-dispatcher-gui.svg
	DESTINATION "${CMAKE_INSTALL_DATADIR}/lomiri-url-dispatcher/gui/")
install(FILES
	${CMAKE_CURRENT_BINARY_DIR}/lomiri-url-dispatcher-gui.desktop
	DESTINATION "${CMAKE_INSTALL_DATADIR}/applications/")

configure_file(${DESKTOP_FILE}.in.in ${DESKTOP_FILE}.in)
add_custom_target(${DESKTOP_FILE} ALL
    COMMENT "Merging translations into ${DESKTOP_FILE}..."
    COMMAND ${GETTEXT_MSGFMT_EXECUTABLE}
            --desktop --template=${CMAKE_CURRENT_BINARY_DIR}/${DESKTOP_FILE}.in
            -o ${DESKTOP_FILE}
            -d ${CMAKE_SOURCE_DIR}/po
)

add_executable(lomiri-url-dispatcher-qml-runner qml-runner.cpp)
target_link_libraries(lomiri-url-dispatcher-qml-runner PRIVATE Qt::Gui Qt::Qml Qt::Quick)
install(TARGETS lomiri-url-dispatcher-qml-runner
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
