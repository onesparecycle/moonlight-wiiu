// SPDX-License-Identifier: GPL-3.0-or-later
// WASI preview 1, just the operations used by this build. The only preopen
// points at an in-memory Map. This adapter has no access to the host filesystem.
function sdCard(memory, files, locked, saved) {
  const handles = new Map(), dirs = new Set([".", "warpu", "warpu/runtime"]);
  let next = 4;
  const bytes = () => new Uint8Array(memory().buffer);
  const view = () => new DataView(memory().buffer);
  const word = (p,v) => view().setUint32(p,v,true);
  const wide = (p,v) => view().setBigUint64(p,BigInt(v),true);
  function path(ptr,n) {
    return decoder.decode(bytes().subarray(ptr,ptr+n)).replace(/^\.\//,"").replace(/\/$/,"");
  }
  function status(name,p) {
    if (!dirs.has(name) && !files.has(name)) return 44;
    bytes().fill(0,p,p+64);
    bytes()[p+16]=dirs.has(name) ? 3 : 4;
    wide(p+24,1);
    wide(p+32,files.get(name)?.length || 0);
    return 0;
  }
  function transfer(fd,iov,n,done,writing) {
    const f=handles.get(fd);
    if (!f && fd>2) return 8;
    if (f && locked && writing) return 69;
    let count=0;
    for (let i=0;i<n;i++) {
      const ptr=view().getUint32(iov+8*i,true);
      let len=view().getUint32(iov+8*i+4,true);
      if (f) {
        const old=files.get(f.name);
        if (writing) {
          if (f.pos+len>512*1024) return 51;
          const data=new Uint8Array(Math.max(f.pos+len,old.length));
          data.set(old);
          data.set(bytes().subarray(ptr,ptr+len),f.pos);
          files.set(f.name,data);
        } else {
          len=Math.min(len,Math.max(0,old.length-f.pos));
          bytes().set(old.subarray(f.pos,f.pos+len),ptr);
        }
        f.pos+=len;
      } else if (!writing) len=0;
      count+=len;
    }
    word(done,count);
    return 0;
  }
  return {
    fd_prestat_get(fd,p) {
      if (fd!==3) return 8;
      word(p,0); word(p+4,1); return 0;
    },
    fd_prestat_dir_name(fd,p) { if(fd!==3) return 8; bytes()[p]=46; return 0; },
    fd_fdstat_get(fd,p) {
      if(fd>3 && !handles.has(fd)) return 8;
      bytes().fill(0,p,p+24); bytes()[p]=fd===3?3:fd<3?2:4;
      wide(p+8,0x3fffffff); wide(p+16,0x3fffffff);
      return 0;
    },
    fd_fdstat_set_flags(){return 0;},
    fd_filestat_get(fd,p){return status(handles.get(fd)?.name,p);},
    fd_close(fd){return handles.delete(fd)?0:8;},
    fd_read(...args){return transfer(...args,false);},
    fd_write(...args){return transfer(...args,true);},
    fd_seek(fd,offset,origin,p) {
      const f=handles.get(fd);
      if(!f) return 8;
      const pos=Number(offset)+(origin===0?0:origin===1?f.pos:files.get(f.name).length);
      if (pos<0 || pos>512*1024) return 28;
      f.pos=pos; wide(p,pos); return 0;
    },
    path_open(fd,lookup,p,n,flags,rights,inherit,mode,out) {
      const name=path(p,n);
      if (fd!==3 || !name.startsWith("warpu/") || name.includes("..")) return 2;
      if (dirs.has(name)) return 31;
      if (locked && (flags&9)) return 69;
      if (!files.has(name) && !(flags&1)) return 44;
      if (files.has(name) && (flags&4)) return 20;
      if (!files.has(name) || flags&8) files.set(name,new Uint8Array());
      handles.set(next,{name,pos:(mode&1)?files.get(name).length:0});
      word(out,next++); return 0;
    },
    path_filestat_get(fd,flags,p,n,out){return status(path(p,n),out);},
    path_create_directory(fd,p,n) {
      const name=path(p,n);
      if(dirs.has(name)) return 20;
      if(locked) return 69;
      dirs.add(name); return 0;
    },
    path_unlink_file(fd,p,n){return locked?69:files.delete(path(p,n))?0:44;},
    path_remove_directory(){return 44;},
    path_rename(fd,p,n,to,q,m){
      const src=path(p,n), dest=path(q,m);
      if (locked) return 69;
      if (!files.has(src)) return 44;
      files.set(dest,files.get(src)); files.delete(src);
      if (dest===profile) saved();
      return 0;
    },
    random_get(ptr,n) {
      const slice=bytes().subarray(ptr,ptr+n);
      for (let i=0;i<slice.length;i+=65536) crypto.getRandomValues(slice.subarray(i,i+65536));
      return 0;
    },
    proc_exit(code){throw new Error("WarpU "+code);}
  };
}
