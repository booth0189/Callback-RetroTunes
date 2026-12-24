# Maakt kleine synthetische audiobestanden met tags om de tag-lezer te testen.
import struct, sys, os, base64
out = sys.argv[1]; os.makedirs(out, exist_ok=True)
JPEG = b"\xff\xd8\xff\xe0FAKEJPEGDATA\xff\xd9"

def syncsafe(n): return bytes([(n>>21)&0x7f,(n>>14)&0x7f,(n>>7)&0x7f,n&0x7f])
def frame3(fid, data): return fid.encode()+struct.pack(">I",len(data))+b"\0\0"+data
def frame4(fid, data): return fid.encode()+syncsafe(len(data))+b"\0\0"+data

def mp3_frames(n):
    # MPEG1 Layer3 128kbps 44.1kHz stereo: 417 bytes/frame; eerste frame met Xing-header
    hdr=b"\xff\xfb\x90\x00"; size=417
    first=bytearray(hdr+b"\0"*(size-4)); x=4+32
    first[x:x+4]=b"Xing"; first[x+4:x+8]=struct.pack(">I",1); first[x+8:x+12]=struct.pack(">I",n)
    return bytes(first)+ (hdr+b"\0"*(size-4))*(n-1)

# MP3 met ID3v2.3, UTF-16 titel, APIC
utf16=lambda s: b"\x01\xff\xfe"+s.encode("utf-16-le")
frames = frame3("TIT2", utf16("Héllo Wörld")) + frame3("TPE1", b"\x00Artist A") + frame3("TALB", b"\x03Album \xc3\xa9") \
  + frame3("TCON", b"\x00(17)") + frame3("TRCK", b"\x003/12") + frame3("TYER", b"\x001999") + frame3("TPE2", b"\x00Various") \
  + frame3("APIC", b"\x00image/jpeg\x00\x03desc\x00"+JPEG)
tag=b"ID3\x03\x00\x00"+syncsafe(len(frames)+64)+frames+b"\0"*64
open(f"{out}/a.mp3","wb").write(tag+mp3_frames(1000))   # 1000*1152/44100 = 26.12 s

# MP3 v2.4 utf-8, CBR (geen Xing), met ID3v1 voor genre
frames = frame4("TIT2", b"\x03Song v24") + frame4("TPE1", b"\x03Art\x00Second") + frame4("TDRC", b"\x032004-05-01")
tag=b"ID3\x04\x00\x00"+syncsafe(len(frames))+frames
body=(b"\xff\xfb\x90\x00"+b"\0"*413)*500
v1=b"TAG"+b"T1".ljust(30,b"\0")+b"A1".ljust(30,b"\0")+b"Alb1".ljust(30,b"\0")+b"2001"+b"\0"*28+b"\0\x07"+bytes([13])
open(f"{out}/b.mp3","wb").write(tag+body+v1)  # ~ 500*417*8/128 = 13.03 s

# FLAC
def blk(t,data,last=False): return bytes([(0x80 if last else 0)|t])+struct.pack(">I",len(data))[1:]+data
sr=44100; total=sr*90
si=bytearray(34); v=(sr<<44)|(1<<41)|(15<<36)|total; si[10:18]=v.to_bytes(8,"big")
def vc(pairs):
    b=struct.pack("<I",3)+b"ref"+struct.pack("<I",len(pairs))
    for p in pairs: e=p.encode(); b+=struct.pack("<I",len(e))+e
    return b
pic=struct.pack(">I",3)+struct.pack(">I",10)+b"image/jpeg"+struct.pack(">I",0)+b"\0"*16+struct.pack(">I",len(JPEG))+JPEG
open(f"{out}/c.flac","wb").write(b"fLaC"+blk(0,bytes(si))+blk(4,vc(["TITLE=Flac Song","artist=Flac Artist","ALBUM=FA","ALBUMARTIST=FAA","TRACKNUMBER=7","DISCNUMBER=2/2","DATE=2010","GENRE=Jazz"]))+blk(6,pic,True)+b"\0"*100)

# M4A
def atom(t,data): return struct.pack(">I",8+len(data))+t+data
def item(t,payload,kind=1): return atom(t, atom(b"data", struct.pack(">I",kind)+b"\0\0\0\0"+payload))
ilst=atom(b"ilst", item(b"\xa9nam","M4A Titel".encode()) + item(b"\xa9ART",b"M4A Artist") + item(b"\xa9alb",b"M4A Album")
     + item(b"trkn",b"\0\0\0\x05\0\x0a\0\0",0) + item(b"\xa9day",b"2015-01-01") + item(b"gnre",b"\0\x0e",0) + item(b"covr",JPEG,13))
meta=atom(b"meta", b"\0\0\0\0"+atom(b"hdlr",b"\0"*25)+ilst)
mvhd=atom(b"mvhd", b"\0\0\0\0"+b"\0"*8+struct.pack(">II",1000,185500)+b"\0"*80)
moov=atom(b"moov", mvhd+atom(b"udta",meta))
open(f"{out}/d.m4a","wb").write(atom(b"ftyp",b"M4A \0\0\0\0")+atom(b"mdat",b"\0"*50)+moov)

# Ogg Opus / Vorbis
def page(serial, seq, granule, packets, htype=0):
    segs=b""; data=b""
    for p in packets:
        n=len(p)
        while n>=255: segs+=b"\xff"; n-=255
        segs+=bytes([n]); data+=p
    return b"OggS\0"+bytes([htype])+struct.pack("<qIII",granule,serial,seq,0)+bytes([len(segs)])+segs+data
mbp=base64.b64encode(pic).decode()
tags=b"OpusTags"+vc(["TITLE=Opus Song","ARTIST=Opus Artist","METADATA_BLOCK_PICTURE="+mbp]+["PAD=%s"%("x"*300)])
head=b"OpusHead\x01\x02"+struct.pack("<H",312)+struct.pack("<I",48000)+b"\0\0\0"
open(f"{out}/e.opus","wb").write(page(7,0,0,[head],2)+page(7,1,0,[tags])+page(7,2,48000*60+312,[b"\0"*20],4))
vhead=b"\x01vorbis"+struct.pack("<IBI",0,2,44100)+b"\0"*13
vtags=b"\x03vorbis"+vc(["TITLE=Vorbis Song","ARTIST=V"])+b"\x01"
open(f"{out}/f.ogg","wb").write(page(9,0,0,[vhead],2)+page(9,1,0,[vtags])+page(9,2,44100*30,[b"\0"*20],4))
print("ok")
