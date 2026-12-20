#ifndef ASCIIWALL_ENVIRONMENT_H
#define ASCIIWALL_ENVIRONMENT_H

/* Build mode is independent of Windows package identity. */
#ifndef ASCIIWALL_DEV
#define ASCIIWALL_DEV 1
#endif
#if ASCIIWALL_DEV == 1
#define ASCIIWALL_ENVIRONMENT "DEV"
#define ASCIIWALL_PROFILE L"AsciiWall.Dev"
#define ASCIIWALL_SAVER L"asciiwall-dev.scr"
#define ASCIIWALL_LABEL L"AsciiWall (DEV)"
#elif ASCIIWALL_DEV == 0
#define ASCIIWALL_ENVIRONMENT "PROD"
#define ASCIIWALL_PROFILE L"AsciiWall"
#define ASCIIWALL_SAVER L"asciiwall.scr"
#define ASCIIWALL_LABEL L"AsciiWall"
#else
#error Invalid ASCIIWALL_DEV build flag
#endif

#endif
