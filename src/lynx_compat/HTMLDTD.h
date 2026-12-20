#ifndef HTMLDTD_H
#define HTMLDTD_H
#include <SGML.h>
#include <hdr_HTMLDTD.h>

/* Retained attributes for links and GET forms. */
#define HTML_A_HREF 0
#define HTML_A_ATTRIBUTES 1

#define HTML_FORM_ACTION 0
#define HTML_FORM_METHOD 1
#define HTML_FORM_ATTRIBUTES 2

#define HTML_INPUT_NAME 0
#define HTML_INPUT_TYPE 1
#define HTML_INPUT_VALUE 2
#define HTML_INPUT_ATTRIBUTES 3

extern const SGML_dtd HTML_dtd;
extern const HTTag HTTag_unrecognized;
extern const char *HTMLEntityText(const char *name);
extern const char *HTMLEntityNumeric(unsigned int code, char *scratch);
#endif
