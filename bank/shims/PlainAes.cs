// Copyright 2026 Alizé contributors. GPLv3 or any later version.
using System;
using System.Security.Cryptography;

namespace PKHeX.Core;

/// <summary> AES without any library of the system. For save files only: not hardened against timing. </summary>
public sealed class PlainAes : IAesCryptographyProvider
{
    public IAesCryptographyProvider.IAes Create(byte[] key, CipherMode mode, PaddingMode padding, byte[]? iv = null)
    {
        if (padding != PaddingMode.None)
            throw new NotSupportedException();
        return new Session(key, iv);
    }

    private static readonly byte[] Box = new byte[256];
    private static readonly byte[] Back = new byte[256];

    static PlainAes()
    {
        byte p = 1, q = 1;
        do
        {
            p = (byte)(p ^ (p << 1) ^ ((p & 0x80) != 0 ? 0x1B : 0));
            q ^= (byte)(q << 1);
            q ^= (byte)(q << 2);
            q ^= (byte)(q << 4);
            if ((q & 0x80) != 0)
                q ^= 0x09;
            var x = (byte)(q ^ Turn(q, 1) ^ Turn(q, 2) ^ Turn(q, 3) ^ Turn(q, 4) ^ 0x63);
            Box[p] = x;
            Back[x] = p;
        } while (p != 1);
        Box[0] = 0x63;
        Back[0x63] = 0;
    }

    private static byte Turn(byte v, int by) => (byte)((v << by) | (v >> (8 - by)));

    private static byte Times(byte a, int b)
    {
        int r = 0, x = a;
        for (; b != 0; b >>= 1)
        {
            if ((b & 1) != 0)
                r ^= x;
            x = (x << 1) ^ ((x & 0x80) != 0 ? 0x11B : 0);
        }
        return (byte)r;
    }

    private sealed class Session : IAesCryptographyProvider.IAes
    {
        private readonly byte[] keys;
        private readonly byte[] iv;
        private readonly int rounds;

        public Session(byte[] key, byte[]? start)
        {
            iv = start is null ? new byte[16] : (byte[])start.Clone();
            var words = key.Length / 4;
            rounds = words + 6;
            keys = new byte[16 * (rounds + 1)];
            key.CopyTo(keys, 0);
            byte round = 1;
            Span<byte> t = stackalloc byte[4];
            for (int i = words; i < 4 * (rounds + 1); i++)
            {
                keys.AsSpan((i - 1) * 4, 4).CopyTo(t);
                if (i % words == 0)
                {
                    (t[0], t[1], t[2], t[3]) = ((byte)(Box[t[1]] ^ round), Box[t[2]], Box[t[3]], Box[t[0]]);
                    round = Times(round, 2);
                }
                else if (words > 6 && i % words == 4)
                {
                    for (int k = 0; k < 4; k++)
                        t[k] = Box[t[k]];
                }
                for (int k = 0; k < 4; k++)
                    keys[(i * 4) + k] = (byte)(keys[((i - words) * 4) + k] ^ t[k]);
            }
        }

        private void Mix(Span<byte> s, int round)
        {
            for (int i = 0; i < 16; i++)
                s[i] ^= keys[(round * 16) + i];
        }

        private void Lock(Span<byte> s)
        {
            Span<byte> t = stackalloc byte[16];
            Mix(s, 0);
            for (int r = 1; r <= rounds; r++)
            {
                for (int i = 0; i < 16; i++)
                    t[i] = Box[s[(i + ((i & 3) * 4)) & 15]];
                for (int c = 0; c < 16; c += 4)
                {
                    if (r == rounds)
                    {
                        t.Slice(c, 4).CopyTo(s[c..]);
                        continue;
                    }
                    byte a0 = t[c], a1 = t[c + 1], a2 = t[c + 2], a3 = t[c + 3];
                    s[c] = (byte)(Times(a0, 2) ^ Times(a1, 3) ^ a2 ^ a3);
                    s[c + 1] = (byte)(a0 ^ Times(a1, 2) ^ Times(a2, 3) ^ a3);
                    s[c + 2] = (byte)(a0 ^ a1 ^ Times(a2, 2) ^ Times(a3, 3));
                    s[c + 3] = (byte)(Times(a0, 3) ^ a1 ^ a2 ^ Times(a3, 2));
                }
                Mix(s, r);
            }
        }

        private void Open(Span<byte> s)
        {
            Span<byte> t = stackalloc byte[16];
            Mix(s, rounds);
            for (int r = rounds - 1; r >= 0; r--)
            {
                for (int i = 0; i < 16; i++)
                    t[(i + ((i & 3) * 4)) & 15] = Back[s[i]];
                Mix(t, r);
                for (int c = 0; c < 16; c += 4)
                {
                    if (r == 0)
                    {
                        t.Slice(c, 4).CopyTo(s[c..]);
                        continue;
                    }
                    byte a0 = t[c], a1 = t[c + 1], a2 = t[c + 2], a3 = t[c + 3];
                    s[c] = (byte)(Times(a0, 14) ^ Times(a1, 11) ^ Times(a2, 13) ^ Times(a3, 9));
                    s[c + 1] = (byte)(Times(a0, 9) ^ Times(a1, 14) ^ Times(a2, 11) ^ Times(a3, 13));
                    s[c + 2] = (byte)(Times(a0, 13) ^ Times(a1, 9) ^ Times(a2, 14) ^ Times(a3, 11));
                    s[c + 3] = (byte)(Times(a0, 11) ^ Times(a1, 13) ^ Times(a2, 9) ^ Times(a3, 14));
                }
            }
        }

        public void EncryptEcb(ReadOnlySpan<byte> plaintext, Span<byte> destination) => Run(plaintext, destination, true, false);
        public void DecryptEcb(ReadOnlySpan<byte> ciphertext, Span<byte> destination) => Run(ciphertext, destination, false, false);
        public void EncryptCbc(ReadOnlySpan<byte> plaintext, Span<byte> destination) => Run(plaintext, destination, true, true);
        public void DecryptCbc(ReadOnlySpan<byte> ciphertext, Span<byte> destination) => Run(ciphertext, destination, false, true);

        private void Run(ReadOnlySpan<byte> from, Span<byte> to, bool locking, bool chain)
        {
            Span<byte> s = stackalloc byte[16], last = stackalloc byte[16], read = stackalloc byte[16];
            iv.CopyTo(last);
            for (int at = 0; at + 16 <= from.Length; at += 16)
            {
                from.Slice(at, 16).CopyTo(s);
                s.CopyTo(read);
                if (chain && locking)
                    Xor(s, last);
                if (locking)
                    Lock(s);
                else
                    Open(s);
                if (chain && !locking)
                    Xor(s, last);
                (locking ? s : read).CopyTo(last);
                s.CopyTo(to[at..]);
            }
        }

        private static void Xor(Span<byte> a, ReadOnlySpan<byte> b)
        {
            for (int i = 0; i < 16; i++)
                a[i] ^= b[i];
        }

        public void Dispose() { }
    }
}

/// <summary> For the tests, which compare these with the system's own. </summary>
public static class PlainHashes
{
    public static byte[] Sha1(byte[] d) { var h = new byte[20]; SHA1.HashData(d, h); return h; }
    public static byte[] Sha256(byte[] d) { var h = new byte[32]; SHA256.HashData(d, h); return h; }
    public static byte[] Md5(byte[] d) { var h = new byte[16]; MD5.HashData(d, h); return h; }
}
