# JUCE 8.0.10's Linux web view reads its pipe without waiting, so a message larger than the pipe
# buffer is cut short and the stream loses sync. Wait for the rest of a message once it has started.
set(F "${JUCE_DIR}/modules/juce_gui_extra/native/juce_WebBrowserComponent_linux.cpp")
file(READ "${F}" S)
if(NOT S MATCHES "voxboxWait")
  string(REPLACE "if (readIntoBuffer (buffer) != numBytesExpected)" "if (readIntoBuffer (buffer, true) != numBytesExpected)" S "${S}")
  string(REPLACE "size_t readIntoBuffer (Span<char> target) const" "size_t readIntoBuffer (Span<char> target, bool voxboxWait = false) const" S "${S}")
  string(REPLACE "if (bytesThisTime != 0 && errno == EINTR)\n                    continue;" "if (bytesThisTime != 0 && errno == EINTR)\n                    continue;\n\n                if (bytesThisTime < 0 && (errno == EAGAIN || errno == EWOULDBLOCK) && (voxboxWait || pos > 0))\n                {\n                    pollfd p { inChannel, POLLIN, 0 };\n\n                    if (poll (&p, 1, 5000) > 0)\n                        continue;\n                }" S "${S}")
  if(NOT S MATCHES "voxboxWait \\|\\| pos")
    message(FATAL_ERROR "Could not patch JUCE for Linux; the source has changed.")
  endif()
  file(WRITE "${F}" "${S}")
endif()
