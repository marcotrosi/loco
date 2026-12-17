#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>

typedef char bool;
#define true ((bool)1)
#define false ((bool)0)

#define LINES_PER_MALLOC   ((size_t)256)
#define BYTES_PER_MALLOC   ((size_t)65536)
#define MAX_REPLSTRING_LEN 256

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
   printf("VERSION: 0.2\n");
}

/* length of the longest common string at the start of lines[first] .. lines[count-1],
 * 0 if there is no line to compare */
size_t commonPrefixLength(char **lines, size_t first, size_t count)
{
   size_t col = 0u;
   size_t line;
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
         return col;
      }

      for(line = first + 1u ; line < count ; line++)
      {
         if(lines[line][col] != c)
         {
            return col;
         }
      }

      col++;
   }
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
   char ReplChar                         = '\0';
   char ReplString[MAX_REPLSTRING_LEN]   = {'\0'};
   int                     Character     = '\0';
   bool                    NewLine       = true;
   char                  **Lines         = NULL;
   char                   *Text          = NULL;
   unsigned long long int  MemNumOfLines = 0u;
   unsigned long long int  MemNumOfBytes = 0u;
   unsigned long long int  TextLen       = 0u;
   unsigned long long int  Line          = 0u;
   unsigned char           FirstLineDetect  = 0u;
   unsigned char           FirstLineProcess = 0u;
   unsigned long long int  Byte          = 0u;
   unsigned long long int  Column        = 0u;
   unsigned long long int  NumberOfLines = 0u;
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
               ReplChar = optarg[0];
               replaceC = true;
               break;
            }
         case 'R':
            {
               strncpy(ReplString, optarg, MAX_REPLSTRING_LEN-1); /* strncpy does not append \0 */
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

   if(help || (print==false && delete==false && replaceC==false && replaceS==false))
   {
      printHelp();
      return 0;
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

   if((print + delete + replaceS + replaceC) > 1) /* as C doesn't have a logical exclusive OR operator, I'm making use of true being defined as 1 */
   {
      fprintf(stderr, "loco error: the options -p -d -r -R are mutual exclusive. pick one.\n");
      printUsage();
      return 9;
   }
   /* >>> */

   /* read input <<< */
   while(true)
   {
      if(TextLen == MemNumOfBytes) /* always keeps room for the terminating '\0' */
      {
         MemNumOfBytes = MemNumOfBytes + BYTES_PER_MALLOC;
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
   while(true)
   {
      if(Line == MemNumOfLines)
      {
         MemNumOfLines = MemNumOfLines + LINES_PER_MALLOC;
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
      Column = commonPrefixLength(Lines, (size_t)FirstLineDetect, (size_t)NumberOfLines);

      if(replaceC)
      {
         /* FirstLineProcess >= FirstLineDetect, so these lines are at least Column long */
         for(Line=FirstLineProcess ; Line < NumberOfLines ; Line++) /* iterate lines */
         {
            memset(Lines[Line], ReplChar, (size_t)Column);
         }
      }

      if(replaceS && (Column == 0))
      {
         ReplString[0] = '\0';
      }

      if(replaceC)
      {
         Column = 0;
      }

      for(Line=0 ; Line < NumberOfLines ; Line++)
      {
         if( ((Line == 0) && (ignore || skip)) || ((Line == 1) && (ignore && skip)) )
         {
            printf("%s\n", Lines[Line]);
            continue;
         }
         printf("%s%s\n", ReplString, &(Lines[Line][Column]));
      }
   }
   /* >>> */

   /* print common part <<< */
   if(print)
   {
      Column = commonPrefixLength(Lines, (size_t)FirstLineDetect, (size_t)NumberOfLines);

      if(Column > 0u)
      {
         fwrite(Lines[FirstLineDetect], 1u, (size_t)Column, stdout);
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
