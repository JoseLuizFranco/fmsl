package br.pucgo.fm.runtime;

import java.math.BigDecimal;
import java.math.RoundingMode;

/**
 * Funções auxiliares usadas pelo código Java gerado pelo fmc.
 * Garantem que a semântica seja IDÊNTICA à do interpretador em C
 * (formatação de decimais, igualdade de textos, divisão por zero).
 */
public final class FM {
    private FM() { }

    public static String txt(long v) { return Long.toString(v); }
    public static String txt(boolean v) { return v ? "verdadeiro" : "falso"; }
    public static String txt(String v) { return v; }

    /** decimal -> texto: 2 casas, sem zeros à direita, mínimo de 1 casa (20.0, 17.5, 3.33). */
    public static String txt(double v) {
        if (!Double.isFinite(v)) return Double.toString(v);
        String s = new BigDecimal(v).setScale(2, RoundingMode.HALF_EVEN).toPlainString();
        if (s.equals("-0.00")) s = "0.00";
        int fim = s.length();
        while (fim > 2 && s.charAt(fim - 1) == '0' && s.charAt(fim - 2) != '.') fim--;
        return s.substring(0, fim);
    }

    public static boolean igual(String a, String b) { return a.equals(b); }

    public static long div(long a, long b) {
        if (b == 0) throw new ErroExecucaoFM("EXE01", "divisão por zero");
        return a / b;
    }

    public static double div(double a, double b) {
        if (b == 0) throw new ErroExecucaoFM("EXE01", "divisão por zero");
        return a / b;
    }

    public static long mod(long a, long b) {
        if (b == 0) throw new ErroExecucaoFM("EXE01", "divisão por zero (resto)");
        return a % b;
    }

    /** Remove códigos de cor &a, &l... (usado no console). */
    public static String semCores(String s) {
        return s.replaceAll("&[0-9a-fk-orA-FK-OR]", "");
    }

    /** Converte &a -> §a (formato de cor do Minecraft). */
    public static String cores(String s) {
        return s.replaceAll("&([0-9a-fk-orA-FK-OR])", "§$1");
    }
}
