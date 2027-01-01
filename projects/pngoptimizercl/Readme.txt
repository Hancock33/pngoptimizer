-----------------------------------------------------------------------------
  PngOptimizerCL - Copyright (C) 2002/2027 Hadrien Nilsson - psydk.org
-----------------------------------------------------------------------------

  This program is free software; you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation; either version 2 of the License, or
  (at your option) any later version.

  This program is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
  GNU General Public License for more details.

  You should have received a copy of the GNU General Public License
  along with this program; if not, write to the Free Software
  Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
-----------------------------------------------------------------------------

Platform  : Windows/Linux - x86/x64
Licence   : GNU GPL 2
Version   : 2.7.1
Home page : http://psydk.org/pngoptimizer
Contact   : pngoptimizer@psydk.org

This is the command-line version of PngOptimizer.
Please refer to the PngOptimizer Readme.txt file for more information.

Run pngoptimizercl with no arguments to display the usage.

== About the KeepBackgroundColor option ==

By default, PngOptimizerCL will remove any background colour information found in a PNG (bkGD chunk).
If the option is provided, the background colour information will be kept.

KeepBackgroundColor can also receive an argument:

- Use KeepBackgroundColor:R (or 0) to remove any background colour information (same as no KeepBackgroundColor option)
- Use KeepBackgroundColor:K (or 1) to keep background colour information if present (default argument)
- Use KeepBackgroundColor:F (or 2) to force a background colour. The colour is specified with
  the BkColor option and a colour in hexadecimal RGB format. Example:

pngoptimizercl -file:"myfile.png" -KeepBackgroundColor:F -BkColor:FF425A

== About the KeepTextualData option ==

By default, PngOptimizerCL will remove any textual data information found in a PNG.
If the option is provided, the textual information found as tEXt chunks will be kept.
Note that other types of text chunks are currently not supported and will be removed (like iTXt chunks).

KeepTextualData can also receive an argument:

- Use KeepTextualData:R (or 0) to remove tEXt chunks (as if no option were provided)
- Use KeepTextualData:K (or 1) to keep tEXt chunks
- Use KeepTextualData:F (or 2) to remove all tEXt chunks and force one, using a key/data pair provided
  with the ForcedTextKeyword and ForcedTextData options. Example:

pngoptimizercl -file:"myfile.png" -KeepTextualData:F -ForcedTextKeyword:Author -ForcedTextData:"Hadrien Nilsson"

== About the Jobs option ==

By default, PngOptimizerCL optimises several files at the same time, depending on the number of
processors, the available memory and the size of the largest image. Messages are still displayed in the order of the files.

- Use Jobs:N to optimise N files at the same time (64 at most)
- Use Jobs:0, or leave the option out, to choose the number automatically
- Use Jobs:1 to optimise files one after the other

pngoptimizercl -file:"*.png" -Jobs:4

== About the KeepFrameControl option ==

With an APNG file, you can change the play speed by changing the fcTL chunk delay_num and delay_den:
- Use KeepFrameControl:K (or 1) to keep the fcTL chunk as-is (default argument)
- Use KeepFrameControl:F (or 2) with -ForcedDelayNumerator:XX and -ForcedDelayDenominator:YY.
  XX/YY is a fraction of a second. For example, -ForcedDelayNumerator:1 -ForcedDelayDenominator:30 means
  the animation will play at 30 frames per second.

