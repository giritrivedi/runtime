using System;
using System.Runtime.CompilerServices;

struct ThreeLongs
{
    public long A;
    public long B;
    public long C;
}

class Program
{
    [MethodImpl(MethodImplOptions.NoInlining)]
    static ref ThreeLongs At(ThreeLongs[] a, int i) => ref a[i];

    [MethodImpl(MethodImplOptions.NoInlining)]
    static ref ThreeLongs AtLong(ThreeLongs[] a, long i) => ref a[i];

    public static int s390xHw()
    {
        ThreeLongs[] a = new ThreeLongs[5];

        for (int i = 0; i < a.Length; i++)
        {
            ref ThreeLongs e = ref At(a, i);
            e.A = i * 1000L + 1;
            e.B = i * 1000L + 2;
            e.C = i * 1000L + 3;
        }

        for (int i = 0; i < a.Length; i++)
        {
            ref ThreeLongs e = ref AtLong(a, i);
            if (e.A != i * 1000L + 1) return 1;
            if (e.B != i * 1000L + 2) return 2;
            if (e.C != i * 1000L + 3) return 3;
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
