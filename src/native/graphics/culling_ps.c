/* Rear XZ basis. Keep both multiplies rounded before addition. */
static inline void td_cone(float x,float z,float dx,float dz,float *depth,float *side){
#ifdef ESPRESSO
    float a,b;
    __asm__(".machine push\n\t.machine gekko\n\t"
            "ps_merge00 %0,%4,%5\n\tps_merge00 %1,%5,%6\n\t"
            "ps_muls0 %0,%0,%2\n\tps_muls0 %1,%1,%3\n\t"
            "ps_add %0,%0,%1\n\tps_merge11 %1,%0,%0\n\t.machine pop"
            : "=&f"(a),"=&f"(b): "f"(x),"f"(z),"f"(dx),"f"(dz),"f"(-dx));
    *depth=a;*side=b;
#else
    *depth=x*dx+z*dz;*side=x*dz-z*dx;
#endif
}
#ifdef TD_SYNTHETIC
int td_cone_oracle(unsigned k){
    volatile float data[]={-7.25f,19.375f,0.6f,0.8f};
    float x=data[0]+k,z=data[1]-3*k,dx=k&1?-data[2]:data[2],dz=data[3];
    volatile float a=x*dx,b=z*dz,c=x*dz,d=z*dx;
    float ref[]={a+b,c-d},out[2];
    td_cone(x,z,dx,dz,out,out+1);
    return memcmp(out,ref,sizeof ref)==0;
}
#endif
