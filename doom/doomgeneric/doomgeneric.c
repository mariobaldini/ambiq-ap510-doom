#include <stdio.h>

#include "m_argv.h"

#include "doomgeneric.h"

pixel_t* DG_ScreenBuffer = NULL;

void M_FindResponseFile(void);
void D_DoomMain (void);


void doomgeneric_Create(int argc, char **argv)
{
	// save arguments
    myargc = argc;
    myargv = argv;

	M_FindResponseFile();

#ifdef DG_VIDEO_BUFFER
	// the platform's drawing buffer is also the output (CMAP256 at 320x200: the same pixels)
	extern byte DG_VIDEO_BUFFER[];
	DG_ScreenBuffer = (pixel_t *) DG_VIDEO_BUFFER;
#else
	DG_ScreenBuffer = malloc(DOOMGENERIC_RESX * DOOMGENERIC_RESY * sizeof(pixel_t));
#endif

	DG_Init();

	D_DoomMain ();
}

