| Boot menu start-up, joystick and color bands - by TjLaZer 2026
	.text
	.globl	_start,gemdos_,bios_,xbios_,superexec,pexec,joyvec,joy,mbut,mousev,mbtn,mdx,mdy,linea,hidem,showm,bandson,bandsoff,split,mpal,spal,bandp,bandbuf,scrl,scrout,memcpy,memset,basepage
_start:	move.l	4(sp),a5
	move.l	12(a5),d0
	add.l	20(a5),d0
	add.l	28(a5),d0
	add.l	#256,d0
	lea	stack_top,sp
	move.l	a5,basepage
	move.l	d0,-(sp)
	move.l	a5,-(sp)
	clr.w	-(sp)
	move.w	#0x4a,-(sp)
	trap	#1
	lea	12(sp),sp
	jsr	main
	clr.w	-(sp)
	trap	#1
	.macro	tcall name,num
\name:	movem.l	d2/a2-a3,-(sp)
	move.l	16(sp),a0
	move.l	20(sp),d0
	move.l	sp,a3
	add.w	d0,d0
	adda.w	d0,a0
	lsr.w	#1,d0
	subq.w	#1,d0
1:	move.w	-(a0),-(sp)
	dbra	d0,1b
	trap	#\num
	move.l	a3,sp
	movem.l	(sp)+,d2/a2-a3
	rts
	.endm
	tcall	gemdos_,1
	tcall	bios_,13
	tcall	xbios_,14
| long pexec(const char *name): registers and stack are saved around the program
pexec:	move.l	4(sp),d0
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	sp,savesp
	clr.l	-(sp)
	pea	nocmd
	move.l	d0,-(sp)
	clr.w	-(sp)
	move.w	#0x4b,-(sp)
	trap	#1
	move.l	savesp,sp
	movem.l	(sp)+,d2-d7/a2-a6
	rts
superexec:
	move.l	4(sp),d0
	movem.l	d2/a2,-(sp)
	move.l	d0,-(sp)
	move.w	#38,-(sp)
	trap	#14
	addq.l	#6,sp
	movem.l	(sp)+,d2/a2
	rts
| a0: the packet, its header and the two sticks
| only the joystick port: the mouse in the other port moves and fires too in this
| mode, only the preview looks at its button
joyvec:	cmp.b	#0xfe,(a0)
	beq.s	1f
	move.b	2(a0),joy
	rts
1:	move.b	1(a0),mbut
	rts
| the mouse, for the color editor: a0 is the header with the buttons, and the steps
mousev:	move.w	d0,-(sp)
	move.b	(a0),mbtn
	move.b	1(a0),d0
	ext.w	d0
	add.w	d0,mdx
	move.b	2(a0),d0
	ext.w	d0
	add.w	d0,mdy
	move.w	(sp)+,d0
	rts
linea:	movem.l	d2/a2,-(sp)
	.word	0xa000
	move.l	a1,d0
	movem.l	(sp)+,d2/a2
	rts
hidem:	movem.l	d2/a2,-(sp)
	.word	0xa00a
	movem.l	(sp)+,d2/a2
	rts
showm:	movem.l	d2/a2,-(sp)
	.word	0xa000
	move.l	8(a0),a1
	clr.w	(a1)
	.word	0xa009
	movem.l	(sp)+,d2/a2
	rts
| bands: a new background color every 8 lines. Both are called through superexec
bandson:
	move.w	sr,-(sp)
	ori.w	#0x700,sr
	move.l	0x120.w,oldtb
	move.b	0xfffffa07.w,oldie
	move.b	0xfffffa13.w,oldim
	clr.b	0xfffffa1b.w
	move.l	#tbint,0x120.w
	tst.w	split
	beq.s	3f
	move.l	#tbint2,0x120.w
3:	bset	#0,0xfffffa07.w
	bset	#0,0xfffffa13.w
	move.w	(sp)+,sr
	move.l	0x456.w,a0
	move.w	0x454.w,d0
	subq.w	#1,d0
1:	tst.l	(a0)+
	beq.s	2f
	dbra	d0,1b
	rts
2:	move.l	#vblint,-(a0)
	tst.w	split
	beq.s	3f
	move.l	#vblint2,(a0)
3:	move.l	a0,slot
	rts
bandsoff:
	move.l	slot,d0
	beq.s	1f
	move.l	d0,a0
	clr.l	(a0)
	clr.l	slot
1:	move.w	sr,-(sp)
	ori.w	#0x700,sr
	clr.b	0xfffffa1b.w
	move.b	oldie,0xfffffa07.w
	move.b	oldim,0xfffffa13.w
	move.l	oldtb,0x120.w
	move.w	(sp)+,sr
	rts
vblint:	move.l	bandp,a0
	move.w	(a0)+,0xffff8240.w
	move.l	a0,bcur
	clr.b	0xfffffa1b.w
	move.b	#8,0xfffffa21.w
	move.b	#8,0xfffffa1b.w
	rts
tbint:	move.l	a0,-(sp)
	move.l	bcur,a0
	move.w	(a0)+,0xffff8240.w
	move.l	a0,bcur
	move.l	(sp)+,a0
	move.b	#0xfe,0xfffffa0f.w
	rte
| void scrl(u16 *strip, u32 *in, int rows, int steps): moves the rows of 20 words to the left, the new bits come from in
scrl:	movem.l	d2-d4/a2-a3,-(sp)
	move.l	24(sp),a2
	move.l	28(sp),a3
	move.l	32(sp),d3
	subq.w	#1,d3
	move.l	36(sp),d4
	subq.w	#1,d4
1:	move.l	(a3),d0
	move.w	d4,d2
	lea	40(a2),a2
2:	move.l	a2,a0
	add.l	d0,d0
	.rept	20
	roxl.w	-(a0)
	.endr
	dbra	d2,2b
	move.l	d0,(a3)+
	dbra	d3,1b
	movem.l	(sp)+,d2-d4/a2-a3
	rts
| void scrout(const u16 *strip, u16 *screen, int rows, int large): in planes 1 to 3; plane 0 is empty already
scrout:	move.l	4(sp),a0
	move.l	8(sp),a1
	move.l	12(sp),d1
	subq.w	#1,d1
	tst.l	16(sp)
	bne	3f
1:	.rept	20
	addq.l	#2,a1
	move.w	(a0)+,d0
	move.w	d0,(a1)+
	move.w	d0,(a1)+
	move.w	d0,(a1)+
	.endr
	dbra	d1,1b
	rts
3:
	.rept	20
	addq.l	#2,a1
	move.w	(a0)+,d0
	move.w	d0,160(a1)
	move.w	d0,(a1)+
	move.w	d0,160(a1)
	move.w	d0,(a1)+
	move.w	d0,160(a1)
	move.w	d0,(a1)+
	.endr
	lea	160(a1),a1
	dbra	d1,3b
	rts
| the same with a screen in two parts: the menu has the colors mpal, and the panel from line 136 on
| gets one of the 4 sets in spal, a new one every 16 lines
vblint2:	lea	mpal,a0
	lea	0xffff8240.w,a1
	moveq	#7,d0
1:	move.l	(a0)+,(a1)+
	dbra	d0,1b
	clr.w	tcnt
	bra	vblint
tbint2:	movem.l	d0/a0-a1,-(sp)
	move.l	bcur,a0
	move.w	(a0)+,0xffff8240.w
	move.l	a0,bcur
	addq.w	#1,tcnt
	move.w	tcnt,d0
	sub.w	#17,d0
	bmi.s	1f
	btst	#0,d0
	bne.s	1f
	cmp.w	#6,d0
	bgt.s	1f
	lsl.w	#4,d0
	lea	spal+2,a0
	adda.w	d0,a0
	lea	0xffff8242.w,a1
	move.w	(a0)+,(a1)+
	move.l	(a0)+,(a1)+
	move.l	(a0)+,(a1)+
	move.l	(a0)+,(a1)+
	move.l	(a0)+,(a1)+
	move.l	(a0)+,(a1)+
	move.l	(a0)+,(a1)+
	move.l	(a0)+,(a1)+
1:	movem.l	(sp)+,d0/a0-a1
	move.b	#0xfe,0xfffffa0f.w
	rte
memcpy:	move.l	4(sp),a1
	move.l	8(sp),a0
	move.l	12(sp),d0
	beq.s	2f
1:	move.b	(a0)+,(a1)+
	subq.l	#1,d0
	bne.s	1b
2:	move.l	4(sp),d0
	rts
memset:	move.l	4(sp),a0
	move.l	8(sp),d1
	move.l	12(sp),d0
	beq.s	2f
1:	move.b	d1,(a0)+
	subq.l	#1,d0
	bne.s	1b
2:	move.l	4(sp),d0
	rts
nocmd:	.byte	0,0,0,0
	.bss
	.even
basepage:	.ds.l	1
savesp:	.ds.l	1
oldtb:	.ds.l	1
slot:	.ds.l	1
bcur:	.ds.l	1
bandp:	.ds.l	1
bandbuf:	.ds.w	160
split:	.ds.w	1
tcnt:	.ds.w	1
mpal:	.ds.w	16
spal:	.ds.w	64
oldie:	.ds.b	1
oldim:	.ds.b	1
mdx:	.ds.w	1
mdy:	.ds.w	1
mbtn:	.ds.b	2
joy:	.ds.b	1
mbut:	.ds.b	1
	.even
	.ds.b	3000
stack_top:
	.ds.l	2
	.text
	.globl	hasaes
| int hasaes(void): is GEM running? appl_init gives an id only then
hasaes:	movem.l	d2-d7/a2-a6,-(sp)
	move.w	#10,ctl
	move.w	#1,ctl+4
	clr.w	glo
	move.w	#-1,iout
	move.l	#apb,d1
	move.w	#200,d0
	trap	#2
	moveq	#0,d0
	tst.w	glo
	beq.s	1f
	moveq	#1,d0
1:	movem.l	(sp)+,d2-d7/a2-a6
	rts
	.data
	.even
apb:	.long	ctl,glo,ini,iout,adi,ado
	.bss
ctl:	.ds.w	6
glo:	.ds.w	16
ini:	.ds.w	16
iout:	.ds.w	8
adi:	.ds.l	4
ado:	.ds.l	2
