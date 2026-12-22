# Compares pictures for the tests that show the same scene in several programs.
Add-Type @'
using System; using System.IO;
public static class Picture {
    // The middle of a .tga file, as high as the picture and just as wide, in 48 x 48 squares of mean brightness.
    public static double[] Middle(string file,int left,int top,int width,int height){
        var b=File.ReadAllBytes(file); int w=b[12]|b[13]<<8,h=b[14]|b[15]<<8,s=b[16]/8,at=18+b[0]; bool down=(b[17]&32)!=0;
        if(b[2]!=2) throw new Exception("Not a plain .tga file");
        if(width==0){width=w;height=h;}
        var r=new double[48*48]; int x0=left+(width-height)/2;
        for(int y=0;y<48;y++)for(int x=0;x<48;x++){
            double sum=0;int n=0;
            for(int v=top+y*height/48;v<top+(y+1)*height/48;v++)for(int u=x0+x*height/48;u<x0+(x+1)*height/48;u++){
                int p=at+((down?v:h-1-v)*w+u)*s; sum+=b[p]+b[p+1]+b[p+2]; n+=3;
            }
            r[y*48+x]=sum/n;
        }
        return r;
    }
    public static double Differ(double[] a,double[] b){double s=0;for(int i=0;i<a.Length;i++)s+=Math.Abs(a[i]-b[i]);return s/a.Length;}
    public static double Mean(double[] a){double s=0;foreach(var v in a)s+=v;return s/a.Length;}
}
'@
