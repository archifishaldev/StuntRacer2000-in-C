#!/usr/bin/env python3
"""Detokenise a BBC BASIC V program.

Usage: basic.py FILE [START_HEX]   (START = offset of the first 0x0D, default 0)
"""
import sys

T = ("OTHERWISE AND DIV EOR MOD OR ERROR LINE OFF STEP SPC TAB( ELSE THEN <ln> OPENIN "
     "PTR PAGE TIME LOMEM HIMEM ABS ACS ADVAL ASC ASN ATN BGET COS COUNT DEG ERL ERR "
     "EVAL EXP EXT FALSE FN GET INKEY INSTR( INT LEN LN LOG NOT OPENUP OPENOUT PI "
     "POINT( POS RAD RND SGN SIN SQR TAN TO TRUE USR VAL VPOS CHR$ GET$ INKEY$ LEFT$( "
     "MID$( RIGHT$( STR$ STRING$( EOF <c6> <c7> <c8> WHEN OF ENDCASE ELSE ENDIF ENDWHILE "
     "PTR PAGE TIME LOMEM HIMEM SOUND BPUT CALL CHAIN CLEAR CLOSE CLG CLS DATA DEF DIM "
     "DRAW END ENDPROC ENVELOPE FOR GOSUB GOTO GCOL IF INPUT LET LOCAL MODE MOVE NEXT ON "
     "VDU PLOT PRINT PROC READ REM REPEAT REPORT RESTORE RETURN RUN STOP COLOUR TRACE "
     "UNTIL WIDTH OSCLI").split()
TOK = {0x7F + i: t for i, t in enumerate(T)}
EXT = {
    0xC6: "SUM BEAT".split(),
    0xC7: ("APPEND AUTO CRUNCH DELETE EDIT HELP LIST LOAD LVAR NEW OLD RENUMBER SAVE "
           "TEXTLOAD TEXTSAVE TWIN TWINO INSTALL").split(),
    0xC8: ("CASE CIRCLE FILL ORIGIN POINT RECTANGLE SWAP WHILE WAIT MOUSE QUIT SYS "
           "INSTALL LIBRARY TINT ELLIPSE BEATS TEMPO VOICES VOICE STEREO OVERLAY").split(),
}


def line_text(b):
    out = []
    i = 0
    quoted = False
    literal = False
    while i < len(b):
        c = b[i]
        if quoted or literal or c < 0x7F:
            if c == 0x22 and not literal:
                quoted = not quoted
            out.append(chr(c) if 32 <= c < 127 else "\\x%02X" % c)
            i += 1
            continue
        if c == 0x8D and i + 3 < len(b) + 1:
            b1, b2, b3 = b[i + 1:i + 4]
            lo = b2 ^ ((b1 << 2) & 0xC0)
            hi = b3 ^ ((b1 << 4) & 0xC0)
            out.append(str(hi << 8 | lo))
            i += 4
            continue
        if c in EXT and i + 1 < len(b):
            names = EXT[c]
            k = b[i + 1] - 0x8E
            out.append(names[k] if 0 <= k < len(names) else "<%02X%02X>" % (c, b[i + 1]))
            i += 2
            continue
        t = TOK.get(c, "<%02X>" % c)
        out.append(t)
        if t in ("REM", "DATA"):
            literal = True
        i += 1
    return "".join(out)


def main():
    d = open(sys.argv[1], "rb").read()
    p = int(sys.argv[2], 16) if len(sys.argv) > 2 else 0
    while p + 3 < len(d) and d[p] == 0x0D and d[p + 1] != 0xFF:
        num = d[p + 1] << 8 | d[p + 2]
        n = d[p + 3]
        print("%5d %s" % (num, line_text(d[p + 4:p + n])))
        p += n


if __name__ == "__main__":
    main()
