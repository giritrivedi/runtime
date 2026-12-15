using System;
using System.Runtime.CompilerServices;

struct ThreeInts
{
    public int A;
    public int B;
    public int C;
}

class Program
{
    [MethodImpl(MethodImplOptions.NoInlining)]
    static ref ThreeInts At(ThreeInts[] a, int i) => ref a[i];

    [MethodImpl(MethodImplOptions.NoInlining)]
    static ref ThreeInts AtLong(ThreeInts[] a, long i) => ref a[i];

    public static int s390xHw()
    {
        ThreeInts[] a = new ThreeInts[5];

        for (int i = 0; i < a.Length; i++)
        {
            ref ThreeInts e = ref At(a, i);
            e.A = i * 100 + 1;
            e.B = i * 100 + 2;
            e.C = i * 100 + 3;
        }

        for (int i = 0; i < a.Length; i++)
        {
            ref ThreeInts e = ref AtLong(a, i);
            if (e.A != i * 100 + 1) return 1;
            if (e.B != i * 100 + 2) return 2;
            if (e.C != i * 100 + 3) return 3;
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
