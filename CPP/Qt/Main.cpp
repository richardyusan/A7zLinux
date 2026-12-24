// Main.cpp : entry point of 7zFM and 7zG

#include "QwImpl.h"

int APIENTRY WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow);

static int Main2()
{
  static char s_CmdLine[1];
  // resources and windows classes use non-zero handle of the program
  return WinMain((HINSTANCE)(uintptr_t)1, NULL, s_CmdLine, SW_SHOWNORMAL);
}

int main(int argc, char **argv)
{
  return Qw_Main(argc, argv, Main2);
}
