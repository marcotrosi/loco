#define _POSIX_C_SOURCE 200809L /* getopt, fileno, isatty with -std=c11 on glibc */

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>

#define INITIAL_LINES   ((size_t)256)   /* the buffers start with this size and double when full */
#define INITIAL_BYTES   ((size_t)65536)

/* functions <<< */
void printHelp(void)
{
   printf("USAGE: loco [-vhpdis] [-r <char>] [-R <string>] [file]\n");
   printf("\n");
   printf("OPTIONS:\n");
   printf("  -p          print longest common string\n");
   printf("  -d          print without longest common string\n");
   printf("  -i          ignore first line completely, second line becomes first line\n");
   printf("  -s          skip, do not change first non-ignored line\n");
   printf("  -r <char>   replace each character of longest common string with <char>\n");
   printf("  -R <string> replace longest common string with <string>\n");
   printf("  -v          print version info\n");
   printf("  -h          print help text\n");
   printf("\n");
}

void printUsage(void)
{
   fprintf(stderr, "USAGE: loco [-vhpdis] [-r <char>] [-R <string>] [file]\n");
   fprintf(stderr, "run 'loco -h' for more information\n");
}

void printVersion(void)
{
   printf("VERSION: 0.3\n");
}

/* true for UTF-8 continuation bytes 10xxxxxx */
bool isUtf8Continuation(char c)
{
   return ((unsigned char)c & 0xC0u) == 0x80u;
}

/* number of bytes of the UTF-8 character starting with c,
 * 1 for ASCII and for bytes that cannot start a multi-byte character */
size_t utf8CharLen(char c)
{
   unsigned char u = (unsigned char)c;

   if((u & 0xE0u) == 0xC0u) return 2u;
   if((u & 0xF0u) == 0xE0u) return 3u;
   if((u & 0xF8u) == 0xF0u) return 4u;
   return 1u;
}

/* true if s is exactly one valid UTF-8 character (ASCII or multi-byte) */
bool isOneUtf8Char(const char *s)
{
   size_t len = utf8CharLen(s[0]);
   size_t i;

   if((s[0] == '\0') || (strlen(s) != len))
   {
      return false;
   }

   if(len == 1u)
   {
      return ((unsigned char)s[0] < 0x80u); /* lone continuation bytes and invalid start bytes are no character */
   }

   for(i = 1u ; i < len ; i++)
   {
      if(!isUtf8Continuation(s[i]))
      {
         return false;
      }
   }

   return true;
}

/* number of UTF-8 characters in the first len bytes of s */
size_t utf8CharCount(const char *s, size_t len)
{
   size_t count = 0u;
   size_t i;

   for(i = 0u ; i < len ; i++)
   {
      if(!isUtf8Continuation(s[i]))
      {
         count++;
      }
   }

   return count;
}

/* length in bytes of the longest common string at the start of lines[first] .. lines[count-1],
 * 0 if there is no line to compare; never ends in the middle of a UTF-8 character */
size_t commonPrefixLength(char **lines, size_t first, size_t count)
{
   size_t col = 0u;
   size_t line;
   size_t lead;
   char   c;

   if(first >= count)
   {
      return 0u;
   }

   while(true)
   {
      c = lines[first][col];

      if(c == '\0')
      {
         break;
      }

      for(line = first + 1u ; line < count ; line++)
      {
         if(lines[line][col] != c)
         {
            break;
         }
      }

      if(line < count)
      {
         break;
      }

      col++;
   }

   /* find the first byte of the last character in the common string, it is the same in all lines */
   lead = col;
   while((lead > 0u) && ((col - lead) < 3u) && isUtf8Continuation(lines[first][lead - 1u]))
   {
      lead--;
   }

   if(lead > 0u)
   {
      lead--;
      if((lead + utf8CharLen(lines[first][lead])) > col) /* last character is incomplete */
      {
         col = lead;
      }
   }

   return col;
}
/* >>> */

int main(int argc, char * const argv[])
{
   
   /* variables <<< */
   int  opt;
   FILE* input                           = stdin;
   bool version                          = false;
   bool help                             = false;
   bool print                            = false;
   bool delete                           = false;
   bool skip                             = false;
   bool ignore                           = false;
   bool replaceC                         = false;
   bool replaceS                         = false;
   const char *ReplChar                  = "";  /* exactly one UTF-8 character */
   size_t NumOfChars                     = 0u;
   size_t Char                           = 0u;
   const char *ReplString                = "";
   int                     Character     = '\0';
   bool                    NewLine       = true;
   char                  **Lines         = NULL;
   char                   *Text          = NULL;
   size_t                  MemNumOfLines = 0u;
   size_t                  MemNumOfBytes = 0u;
   size_t                  TextLen       = 0u;
   size_t                  Line          = 0u;
   size_t                  FirstLineDetect  = 0u;
   size_t                  FirstLineProcess = 0u;
   size_t                  Byte          = 0u;
   size_t                  Column        = 0u;
   size_t                  NumberOfLines = 0u;
   /* >>> */

   /* getopt <<< */
   while((opt = getopt(argc, argv, ":vhpdsir:R:")) != -1)
   {
      switch(opt)
      {
         case 'v':
            {
               version = true;
               break;
            }
         case 'h':
            {
               help = true;
               break;
            }
         case 'p':
            {
               print = true;
               break;
            }
         case 'd':
            {
               delete = true;
               break;
            }
         case 's':
            {
               skip = true;
               FirstLineProcess = 1u;
               break;
            }
         case 'i':
            {
               ignore = true;
               FirstLineDetect = 1u;
               FirstLineProcess = 1u;
               break;
            }
         case 'r':
            {
               if(!isOneUtf8Char(optarg))
               {
                  fprintf(stderr, "loco error: option -r (replace with character) needs exactly one character\n");
                  return 6;
               }
               ReplChar = optarg;
               replaceC = true;
               break;
            }
         case 'R':
            {
               ReplString = optarg;
               replaceS = true;
               break;
            }
         case ':':
            {
               if( optopt == 'r' )
               {
                  fprintf(stderr, "loco error: option -r (replace with character) needs a character value\n");
                  return 6;
               }
               else if( optopt == 'R' )
               {
                  fprintf(stderr, "loco error: option -R (replace with string) needs a string value\n");
                  return 7;
               }
               break;
            }
         case '?':
            {
               fprintf(stderr, "loco error: unknown option => '%c'\n", optopt);
               return 8;
               break;
            }
      }
   }

   if(version)
   {
      printVersion();
      return 0;
   }

   if(help)
   {
      printHelp();
      return 0;
   }

   if((print + delete + replaceS + replaceC) == 0) /* bool promotes to 0 or 1, so the sum counts the chosen options */
   {
      fprintf(stderr, "loco error: one of the options -p -d -r -R is required\n");
      printUsage();
      return 5;
   }

   if((print + delete + replaceS + replaceC) > 1)
   {
      fprintf(stderr, "loco error: the options -p -d -r -R are mutual exclusive. pick one.\n");
      printUsage();
      return 9;
   }

   /* the arguments decide where the text comes from: a file, or stdin for none or "-" */
   if((argc - optind) > 1)
   {
      fprintf(stderr, "loco error: too many arguments\n");
      printUsage();
      return 3;
   }

   if((argc - optind) == 1 && strcmp(argv[optind], "-") != 0)
   {
      input = fopen(argv[optind], "r");
      if(!input)
      {
         fprintf(stderr, "loco error: could not open file '%s': %s\n", argv[optind], strerror(errno));
         return 4;
      }
   }
   else if((argc - optind) == 0 && isatty(fileno(stdin))) /* nothing given, do not wait for typed input */
   {
      fprintf(stderr, "loco error: too few arguments\n");
      printUsage();
      return 2;
   }

   if(skip && ignore)
   {
      FirstLineProcess = 2u;
   }
   /* >>> */

   /* read input <<< */
   while(true)
   {
      if(TextLen == MemNumOfBytes) /* always keeps room for the terminating '\0' */
      {
         if(MemNumOfBytes > (SIZE_MAX / 2u))
         {
            fprintf(stderr, "loco error: could not allocate memory\n");
            return 1;
         }
         MemNumOfBytes = (MemNumOfBytes == 0u) ? INITIAL_BYTES : (MemNumOfBytes * 2u);
         Text = (char *)realloc(Text, MemNumOfBytes * sizeof(char));

         if(Text == NULL)
         {
            fprintf(stderr, "loco error: could not allocate memory\n");
            return 1;
         }
      }

      Character = fgetc(input);

      if(Character == EOF)
      {
         Text[TextLen] = '\0';
         break;
      }

      Text[TextLen] = (char)Character;
      TextLen++;
   }

   if(ferror(input)) /* EOF from fgetc can also mean a read error */
   {
      fprintf(stderr, "loco error: could not read input: %s\n", strerror(errno));
      return 10;
   }

   /* iterate bytes and create lines */
   Byte = 0u;
   NewLine = (TextLen > 0u); /* empty input has no lines, not one empty line */
   while(true)
   {
      if(Line == MemNumOfLines)
      {
         if(MemNumOfLines > (SIZE_MAX / 2u / sizeof(char *)))
         {
            fprintf(stderr, "loco error: could not allocate memory\n");
            return 1;
         }
         MemNumOfLines = (MemNumOfLines == 0u) ? INITIAL_LINES : (MemNumOfLines * 2u);
         Lines = (char **)realloc(Lines, MemNumOfLines * sizeof(char *));
         if(Lines == NULL)
         {
            fprintf(stderr, "loco error: could not allocate memory\n");
            return 1;
         }
      }

      if(NewLine)
      {
         NewLine = false;
         Lines[Line] = &(Text[Byte]);
         Line++;
      }

      if(Byte == TextLen) /* Text[TextLen] is already '\0' */
      {
         NumberOfLines = Line;
         break;
      }

      if(Text[Byte] == '\n')
      {
         Text[Byte] = '\0';

         if((Byte + 1u) < TextLen) /* no empty line after a final '\n' */
         {
            NewLine = true;
         }
      }

      Byte++;
   }
   /* >>> */

   /* delete or replace common part <<< */
   if(delete || replaceS || replaceC)
   {
      Column = commonPrefixLength(Lines, FirstLineDetect, NumberOfLines);

      if(Column > 0u) /* Lines[FirstLineDetect] exists */
      {
         NumOfChars = utf8CharCount(Lines[FirstLineDetect], Column);
      }

      if(replaceS && (Column == 0))
      {
         ReplString = "";
      }

      for(Line=0 ; Line < NumberOfLines ; Line++)
      {
         if(Line < FirstLineProcess) /* ignored or skipped line, print unchanged */
         {
            printf("%s\n", Lines[Line]);
            continue;
         }

         if(replaceC) /* one replacement per character, not per byte */
         {
            for(Char = 0u ; Char < NumOfChars ; Char++)
            {
               fputs(ReplChar, stdout);
            }
         }

         printf("%s%s\n", ReplString, &(Lines[Line][Column]));
      }
   }
   /* >>> */

   /* print common part <<< */
   if(print)
   {
      Column = commonPrefixLength(Lines, FirstLineDetect, NumberOfLines);

      if(Column > 0u)
      {
         fwrite(Lines[FirstLineDetect], 1u, Column, stdout);
      }
      printf("\n");
   }
   /* >>> */

   /* clean up <<< */
   if(Lines != NULL)
   {
      free(Lines);
   }

   if(Text != NULL)
   {
      free(Text);
   }

   if(input != stdin)
   {
      fclose(input);
   }

   if((fflush(stdout) != 0) || ferror(stdout))
   {
      fprintf(stderr, "loco error: could not write output: %s\n", strerror(errno));
      return 11;
   }
   /* >>> */

   return 0;
}

/* vim: fmr=<<<,>>> fdm=marker
 */
