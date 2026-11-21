# The Xbox 360. DXLauncher is not built for the console yet: the engine
# comes first, a title of its own (README.md, Status), so a configure of the
# launcher for it stops here. The branch's host build is linux-x86_64's
# (ports/linux-x86_64/port.cmake), which scripts/dx.sh test builds.
message(FATAL_ERROR "DXLauncher is not built for the Xbox 360 yet, the engine first: ports/xbox360/README.md")
