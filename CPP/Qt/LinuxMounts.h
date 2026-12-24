// LinuxMounts.h : list of mounted disks

#ifndef A7Z_LINUX_MOUNTS_H
#define A7Z_LINUX_MOUNTS_H

#include "../Common/MyString.h"

// the values are same as in Windows (GetDriveType)
#ifndef DRIVE_REMOVABLE
#define DRIVE_REMOVABLE 2
#define DRIVE_FIXED     3
#define DRIVE_REMOTE    4
#define DRIVE_CDROM     5
#define DRIVE_RAMDISK   6
#endif

struct CMountInfo
{
  FString Path;       // with path separator at the end
  FString Device;
  FString FileSystem;
  FString Label;
  unsigned DriveType;
};

// it returns only the disks that user can be interested in. The first item is "/"
bool GetMounts(CObjectVector<CMountInfo> &mounts);

#endif
