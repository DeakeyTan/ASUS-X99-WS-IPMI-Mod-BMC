/* Independent read-only cross-check, Linux little endian, no filesystem mount.
 * Only for the pinned original and the generated lab image. Compile with -lz, assertions on. */
#ifdef NDEBUG
#error Assertions are required
#endif
#include <assert.h>
#include <linux/cramfs_fs.h>
#include <sys/stat.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <zlib.h>
#define LIMIT 33554432
static unsigned char img[LIMIT], *fs, seen[LIMIT/4];
static unsigned limit, files, blocks, pages;
static void walk(struct cramfs_inode n,unsigned depth){
 assert(depth<48 && ++files<80000);
 unsigned p=n.offset*4, length=n.size;
 if(!(S_ISDIR(n.mode)||S_ISLNK(n.mode)||S_ISREG(n.mode))||!length){assert(!p);return;}
 assert(p>=sizeof(struct cramfs_super)&&p<limit);
 if(S_ISDIR(n.mode)){
  unsigned end=p+length; assert(end<=limit);char prev[253]={0};
  while(p<end){
   struct cramfs_inode entry;
   assert(p+sizeof(entry)<=end);
   memcpy(&entry,fs+p,sizeof(entry));p+=sizeof(entry);
   unsigned l=entry.namelen*4;
   char name[253]={0};assert(l && l<=252 && p+l<=end);
   memcpy(name,fs+p,l);
   assert(!strchr(name,'/') && strcmp(prev,name)<0);
   memcpy(prev,name,sizeof(prev));p+=l;
   walk(entry,depth+1);
  }
  assert(p==end);
 }else{
  unsigned count=(length+4095)/4096, first=p+4*count;
  assert(first<limit);
  if(!seen[n.offset]){blocks+=count;seen[n.offset]=1;}
  for(unsigned i=0;i<count;i++){
   uint32_t end;memcpy(&end,fs+p+4*i,4);assert(end>first && end<=limit);
   unsigned char buf[4096];uLongf len=sizeof(buf);
   assert(uncompress(buf,&len,fs+first,end-first)==Z_OK);
   assert(len==(length>=4096?4096:length));
   first=end;length-=len;++pages;
  }
  assert(length==0);
 }
}
static void check(unsigned offset,unsigned bound){
 fs=img+offset;
 struct cramfs_super sb;
 memcpy(&sb,fs,sizeof(sb));
 limit=sb.size;blocks=files=pages=0;
 assert(sb.magic==CRAMFS_MAGIC && !memcmp(sb.signature,CRAMFS_SIGNATURE,16));
 assert(sb.flags==3 && limit<=bound-offset && limit>=sizeof(sb) && !(limit%4096));
 memset(seen,0,sizeof(seen));
 unsigned pos=offsetof(struct cramfs_super,fsid.crc);
 unsigned zero=0;
 uLong sum=crc32(0,fs,pos);
 sum=crc32(sum,(const Bytef*)&zero,4);sum=crc32(sum,fs+pos+4,limit-pos-4);
 assert(sum==sb.fsid.crc);
 walk(sb.root,0);
 assert(sb.fsid.files==files && sb.fsid.blocks==blocks);
 printf("PASS 0x%08x  bytes=%u  files=%u  unique_blocks=%u  decoded_pages=%u  CRC=%08lx\n",offset,limit,files,blocks,pages,sum);
}
int main(int argc,char**argv){
 assert(argc==2);FILE*f=fopen(argv[1],"rb");assert(f);
 assert(fread(img,1,LIMIT,f)==LIMIT && fgetc(f)==EOF);fclose(f);
 check(0x150040,0x12d0000);check(0x14b0000,0x16a0000);return 0;
}
