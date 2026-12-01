/* win_dirent.h -- the small subset of dirent used by the Windows build */

#ifndef SR_WIN_DIRENT_H
#define SR_WIN_DIRENT_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <stdlib.h>
#include <string.h>

struct dirent
{
  char d_name[1024];
};

typedef struct
{
  HANDLE handle;
  WIN32_FIND_DATAW data;
  int first;
  struct dirent entry;
} DIR;

static DIR *opendir(const char *path)
{
  int      n;
  wchar_t  pattern[1024];
  size_t   i;
  DIR     *d;

  if (path == NULL)
    return NULL;
  n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, pattern,
                          (int)(sizeof pattern / sizeof pattern[0]));
  if (n <= 0 || (size_t)n + 2 > sizeof pattern / sizeof pattern[0])
    return NULL;
  i = (size_t)n - 1;
  if (i > 0 && pattern[i - 1] != L'/' && pattern[i - 1] != L'\\')
    pattern[i++] = L'\\';
  pattern[i++] = L'*';
  pattern[i] = L'\0';
  d = (DIR *)malloc(sizeof *d);
  if (d == NULL)
    return NULL;
  d->handle = FindFirstFileW(pattern, &d->data);
  if (d->handle == INVALID_HANDLE_VALUE)
  {
    free(d);
    return NULL;
  }
  d->first = 1;
  return d;
}

static struct dirent *readdir(DIR *d)
{
  if (!d->first && !FindNextFileW(d->handle, &d->data))
    return NULL;
  d->first = 0;
  if (WideCharToMultiByte(CP_UTF8, 0, d->data.cFileName, -1, d->entry.d_name,
                          (int)sizeof d->entry.d_name, NULL, NULL) == 0)
    return NULL;
  return &d->entry;
}

static int closedir(DIR *d)
{
  int rc;

  rc = FindClose(d->handle) ? 0 : -1;
  free(d);
  return rc;
}

#endif
