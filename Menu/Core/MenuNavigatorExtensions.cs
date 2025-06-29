using UnityEngine;

public static class MenuNavigatorExtensions
{
    /// <summary>
    /// Calculates an offset based on the chosen direction.
    /// Kept as a simple switch for broader compiler support.
    /// </summary>
    public static Vector2 GetOffset(Vector2 origin, PanelSlideTransition.SlideDirection dir, Vector2 size)
    {
        switch (dir)
        {
            case PanelSlideTransition.SlideDirection.Left:
                return origin + Vector2.left * size.x;
            case PanelSlideTransition.SlideDirection.Right:
                return origin + Vector2.right * size.x;
            case PanelSlideTransition.SlideDirection.Up:
                return origin + Vector2.up * size.y;
            case PanelSlideTransition.SlideDirection.Down:
                return origin + Vector2.down * size.y;
            default:
                return origin;

        }
    }
}
