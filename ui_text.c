/* ui_text.c -- GB2312 text tables in octal escapes, ASCII source. */
/* Octal escapes are used on purpose: writing raw GB2312 bytes in the
   source makes C51 drop a trailing 0xFD byte. */

#include "ui_cn.h"

char code TXT_TITLE      [] = "\310\367\313\256\275\265\263\276\277\330\326\306\306\367";
char code TXT_ST_SPRAY   [] = "\305\347\316\355";
char code TXT_ST_STOP    [] = "\315\243\326\271";
char code TXT_ST_PAUSE   [] = "\324\335\315\243";
char code TXT_ST_WAIT    [] = "\265\310\264\375";
char code TXT_IN1C       [] = "\310\353\061\072";
char code TXT_IN2C       [] = "\310\353\062\072";
char code TXT_IN1        [] = "\310\353\061\040";
char code TXT_IN2        [] = "\310\353\062\040";
char code TXT_TOUCH      [] = "\264\245";
char code TXT_V1C        [] = "\267\247\061\072";
char code TXT_V2C        [] = "\267\247\062\072";
char code TXT_V1E        [] = "\267\247\061\075";
char code TXT_V2E        [] = "\267\247\062\075";
char code TXT_OPEN       [] = "\277\252";
char code TXT_CLOSE      [] = "\271\330";
char code TXT_TIMER      [] = "\266\250\312\261";
char code TXT_INT        [] = "\274\344\320\252";
char code TXT_INT_S      [] = "\274\344";
char code TXT_SEC        [] = "\303\353";
char code TXT_EN         [] = "\306\364\323\303";
char code TXT_DIS        [] = "\315\243\323\303";
char code TXT_PIR        [] = "\310\310\312\315";
char code TXT_COL        [] = "\264\245\277\330";
char code TXT_LOW        [] = "\265\315";
char code TXT_HIGH       [] = "\270\337";
char code TXT_DLY_TITLE  [] = "\321\323\312\261\311\350\326\303";
char code TXT_MAP_TITLE  [] = "\312\344\263\366\323\263\311\344";
char code TXT_SRC_OFF    [] = "\271\330\261\325";
char code TXT_SRC_TIM    [] = "\266\250\312\261";
char code TXT_SRC_COL    [] = "\264\245\277\330";
char code TXT_SRC_ON     [] = "\263\243\277\252";
char code TXT_SRC_TC     [] = "\327\351\272\317";
char code TXT_INT_TITLE  [] = "\274\344\320\252\305\347\310\367";
char code TXT_SPRAY_S    [] = "\305\347";
char code TXT_STOP_S     [] = "\315\243";
char code TXT_MIN        [] = "\327\356\266\314";
char code TXT_CLK_TITLE  [] = "\311\350\326\303\312\261\274\344";
char code TXT_POL_TITLE  [] = "\312\344\310\353\312\344\263\366\274\253\320\324";
char code TXT_O1         [] = "\263\366\061\040";
char code TXT_O2         [] = "\263\366\062\040";
char code TXT_DIAG       [] = "\325\357\266\317";
char code TXT_COMM_TITLE [] = "\315\250\321\266\262\316\312\375";
char code TXT_ADDR       [] = "\265\330\326\267\040";
char code TXT_BAUD       [] = "\262\250\314\330\040";
char code TXT_MODE       [] = "\304\243\312\275\040";
char code TXT_PRESET     [] = "\324\244\311\350\040";
char code TXT_APPLY      [] = "\310\267\266\250\323\246\323\303";
char code TXT_PS0        [] = "\271\330\261\325";
char code TXT_PS1        [] = "\264\363\317\357\263\243\305\347";
char code TXT_PS2        [] = "\264\277\266\250\312\261";
char code TXT_PS3        [] = "\327\252\324\330\264\245\277\330";
char code TXT_PS4        [] = "\301\252\313\370\277\330\326\306";
char code TXT_MODE2      [] = "\304\243\312\275";
char code TXT_CLASSIC    [] = "\276\255\265\344";
char code TXT_ADV        [] = "\270\337\274\266";
char code TXT_DELAY2     [] = "\321\323\312\261";
char code TXT_SYNC       [] = "\315\254\266\257";
char code TXT_CLS_HINT   [] = "\264\245\305\347\310\310\312\315\315\243";
