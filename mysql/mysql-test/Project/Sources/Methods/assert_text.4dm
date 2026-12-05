//%attributes = {"invisible":true}
// Compares by character codes: "=" on Text ignores case, width and kana type.
#DECLARE($actual : Text; $expected : Text; $label : Text)
ASSERT(Compare strings($actual; $expected; sk char codes)=0; $label+": expected \""+$expected+"\", got \""+$actual+"\"")
