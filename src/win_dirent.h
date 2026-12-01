/* win_dirent.h -- the small subset of dirent used by the Windows build */

#ifndef SR_WIN_DIRENT_H
#define SR_WIN_DIRENT_H

#include <io.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct dirent
{
  char d_name[260];
};

typedef struct
{
  intptr_t handle;
  struct _finddata_t data;
  int first;
  struct dirent entry;
} DIR;

static DIR *opendir(const char *path)
{
  DIR  *d;
  char  pattern[1024];
  size_t n;

  n = strlen(path);
  if (n + 3 > sizeof pattern)
    return NULL;
  memcpy(pattern, path, n);
  if (n > 0 && path[n - 1] != '/' && path[n - 1] != '\\')
    pattern[n++] = '\\';
  pattern[n++] = '*';
  pattern[n] = '\0';
  d = (DIR *)malloc(sizeof *d);
  if (d == NULL)
    return NULL;
  d->handle = _findfirst(pattern, &d->data);
  if (d->handle == -1)
  {
    free(d);
    return NULL;
  }
  d->first = 1;
  return d;
}

static struct dirent *readdir(DIR *d)
{
  if (!d->first && _findnext(d->handle, &d->data) != 0)
    return NULL;
  d->first = 0;
  snprintf(d->entry.d_name, sizeof d->entry.d_name, "%s", d->data.name);
  return &d->entry;
}

static int closedir(DIR *d)
{
  int rc;

  rc = _findclose(d->handle);
  free(d);
  return rc;
}

#endif
