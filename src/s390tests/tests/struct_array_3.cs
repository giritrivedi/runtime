using System;
using System.Runtime.CompilerServices;

struct ThreeBytes
{
    public byte A;
    public byte B;
    public byte C;
}

class Program
{
    [MethodImpl(MethodImplOptions.NoInlining)]
    static ref ThreeBytes At(ThreeBytes[] a, int i) => ref a[i];

    [MethodImpl(MethodImplOptions.NoInlining)]
    static ref ThreeBytes AtLong(ThreeBytes[] a, long i) => ref a[i];

    public static int s390xHw()
    {
        ThreeBytes[] a = new ThreeBytes[5];

        for (int i = 0; i < a.Length; i++)
        {
            ref ThreeBytes e = ref At(a, i);
            e.A = (byte)(i * 10 + 1);
            e.B = (byte)(i * 10 + 2);
            e.C = (byte)(i * 10 + 3);
        }

        for (int i = 0; i < a.Length; i++)
        {
            ref ThreeBytes e = ref AtLong(a, i);
            if (e.A != (byte)(i * 10 + 1)) return 1;
            if (e.B != (byte)(i * 10 + 2)) return 2;
            if (e.C != (byte)(i * 10 + 3)) return 3;
        }

        return 0;
    }

    static int Main()
    {
        int r = s390xHw();
        Console.WriteLine(r == 0 ? "PASS" : "FAIL: " + r);
        return r;
    }
}
