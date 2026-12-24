// LinuxMounts.cpp : list of mounted disks

#include "../Common/Common.h"

#include <dirent.h>
#include <mntent.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../Common/MyVector.h"
#include "../Windows/FileFind.h"

#include "LinuxMounts.h"

static bool IsPrefixed(const char *s, const char *prefix)
{
  return strncmp(s, prefix, strlen(prefix)) == 0;
}

static bool IsInList(const char *s, const char * const *list)
{
  for (; *list; list++)
    if (strcmp(s, *list) == 0)
      return true;
  return false;
}

static const char * const k_NetworkFs[] =
  { "nfs", "nfs4", "cifs", "smb3", "smbfs", "9p", "fuse.sshfs", "fuse.rclone", "davfs", "fuse.davfs2", "ceph", "virtiofs", "vboxsf", "fuse.vmhgfs-fuse", NULL };

static const char * const k_DiskFs[] =
  { "ext2", "ext3", "ext4", "btrfs", "xfs", "zfs", "f2fs", "jfs", "reiserfs", "bcachefs", "nilfs2",
    "vfat", "msdos", "exfat", "ntfs", "ntfs3", "fuseblk", "hfs", "hfsplus", "apfs", "ufs", NULL };

static const char * const k_CdFs[] = { "iso9660", "udf", NULL };

// these folders contain parts of the system and not user disks
static const char * const k_SystemDirs[] =
  { "/boot", "/snap", "/var/snap", "/var/lib", "/proc", "/sys", "/dev", "/run/snapd", "/run/user", "/etc", "/usr", NULL };

static bool IsRemovable(const char *device)
{
  // /dev/sdb1 -> /sys/class/block/sdb1 -> .../block/sdb/sdb1
  const char *name = strrchr(device, '/');
  if (!name || !IsPrefixed(device, "/dev/"))
    return false;
  AString link ("/sys/class/block");
  link += name;
  char *path = realpath(link, NULL);
  if (!path)
    return false;
  AString s (path);
  free(path);
  for (unsigned i = 0; i < 2; i++)
  {
    FILE *f = fopen(s + "/removable", "r");
    if (f)
    {
      const int c = fgetc(f);
      fclose(f);
      return c == '1';
    }
    const int pos = s.ReverseFind_PathSepar();
    if (pos <= 0)
      break;
    s.DeleteFrom((unsigned)pos);
  }
  return false;
}

static void FindLabel(const char *device, FString &label)
{
  struct stat st;
  if (device[0] != '/' || stat(device, &st) != 0 || !S_ISBLK(st.st_mode))
    return;
  const char * const kDir = "/dev/disk/by-label/";
  DIR *dir = opendir(kDir);
  if (!dir)
    return;
  while (const struct dirent *de = readdir(dir))
  {
    struct stat st2;
    if (de->d_name[0] == '.')
      continue;
    if (stat(AString(kDir) + de->d_name, &st2) != 0 || st2.st_rdev != st.st_rdev)
      continue;
    // udev uses "\x20" for special characters
    for (const char *p = de->d_name; *p; p++)
    {
      unsigned v;
      if (p[0] == '\\' && p[1] == 'x' && sscanf(p + 2, "%2x", &v) == 1 && p[2] && p[3])
      {
        label += (char)v;
        p += 3;
      }
      else
        label += *p;
    }
    break;
  }
  closedir(dir);
}

bool GetMounts(CObjectVector<CMountInfo> &mounts)
{
  mounts.Clear();
  {
    CMountInfo &root = mounts.AddNew();
    root.Path = "/";
    root.DriveType = DRIVE_FIXED;
  }
  FILE *f = setmntent("/proc/self/mounts", "r");
  if (!f)
    return true;
  
  char buf[1 << 13];
  struct mntent m;
  while (getmntent_r(f, &m, buf, sizeof(buf)))
  {
    const char *path = m.mnt_dir;
    const bool isRoot = (strcmp(path, "/") == 0);
    unsigned type;
    if (IsInList(m.mnt_type, k_NetworkFs))
      type = DRIVE_REMOTE;
    else if (IsInList(m.mnt_type, k_CdFs))
      type = DRIVE_CDROM;
    else if (IsInList(m.mnt_type, k_DiskFs))
      type = IsRemovable(m.mnt_fsname) ? DRIVE_REMOVABLE : DRIVE_FIXED;
    else if (isRoot)
      type = DRIVE_FIXED;
    else
      continue;

    if (!isRoot)
    {
      bool isSystem = false;
      for (const char * const *p = k_SystemDirs; *p; p++)
        if (IsPrefixed(path, *p) && (path[strlen(*p)] == 0 || path[strlen(*p)] == '/'))
          isSystem = true;
      if (isSystem)
        continue;
      // docker can mount single files
      struct stat st;
      if (type != DRIVE_REMOTE && (stat(path, &st) != 0 || !S_ISDIR(st.st_mode)))
        continue;
    }

    FString path2 (path);
    if (!isRoot)
      path2 += '/';
    CMountInfo *mi = NULL;
    FOR_VECTOR (i, mounts)
      if (mounts[i].Path == path2)
        mi = &mounts[i];
    if (!mi)
      mi = &mounts.AddNew();
    mi->Path = path2;
    mi->Device = m.mnt_fsname;
    mi->FileSystem = m.mnt_type;
    mi->DriveType = type;
    mi->Label.Empty();
    FindLabel(m.mnt_fsname, mi->Label);
  }
  endmntent(f);
  return true;
}

namespace NWindows {
namespace NFile {
namespace NFind {

bool MyGetLogicalDriveStrings(CObjectVector<FString> &driveStrings)
{
  driveStrings.Clear();
  CObjectVector<CMountInfo> mounts;
  if (!GetMounts(mounts))
    return false;
  FOR_VECTOR (i, mounts)
    driveStrings.Add(mounts[i].Path);
  return true;
}

}}}
