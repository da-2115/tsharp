public class benchmark
{
    public static void Main(string[] args)
    {
        long result = 0;

        for (long i = 0l; i < 1000000l; i++)
        {
            result += i;
        }

        Console.WriteLine(result.ToString());
    }
}