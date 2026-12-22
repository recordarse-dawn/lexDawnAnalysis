int twice(int x)
{
    return x * 2;
}

int main()
{
    int a = 2, b = 3;
    {
        char a = 'x';
        printf("%c", a);
    }
    {
        int a = 7;
        b = twice(a);
    }
    if (a < b)
        a = b + 3 * a;
    else
        a = 0;
    return a;
}
