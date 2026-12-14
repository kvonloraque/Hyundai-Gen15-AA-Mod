package pl.hyundai.relay;

/** Texts: Polish on a phone set to Polish, otherwise English. */
final class T {
    private T() { }
    static String t(String pl, String en) { return "pl".equals(java.util.Locale.getDefault().getLanguage()) ? pl : en; }
}
